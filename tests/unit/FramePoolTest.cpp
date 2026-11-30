#include <algorithm>
#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cmath>
#include <cstring>
#include <glm/gtc/matrix_transform.hpp>
#include <mutex>
#include <random>
#include <set>
#include <thread>
#include <utility>
#include <vector>

#include "Resources/SkinnedModel.hpp"
#include "Scene/Fur.hpp"
#include "Util/FramePool.hpp"

using bibo::fur::Environment;
using bibo::fur::GuideHairs;
using bibo::resources::SkinnedModel;
using bibo::util::FramePool;
using glm::vec3;

namespace {
/**
 * The ranges of a call of ParallelFor, sorted
 */
std::vector<std::pair<std::size_t, std::size_t>> Ranges(FramePool& pool,
                                                        std::size_t count,
                                                        std::size_t min_range) {
  std::mutex mutex;
  std::vector<std::pair<std::size_t, std::size_t>> ranges;
  pool.ParallelFor(count, min_range, [&](std::size_t begin, std::size_t end) {
    std::lock_guard<std::mutex> lock(mutex);
    ranges.emplace_back(begin, end);
  });
  std::sort(ranges.begin(), ranges.end());
  return ranges;
}

template <typename T>
bool SameBits(const std::vector<T>& a, const std::vector<T>& b) {
  return a.size() == b.size() &&
         std::memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0;
}

/**
 * Runs f with the shared pool busy, so that the loops inside run on this
 * thread alone (the reference for the results on several threads)
 */
template <typename F>
void OnOneThread(const F& f) {
  FramePool::Shared().ParallelFor(1, 1, [&](std::size_t, std::size_t) { f(); });
}
}  // namespace

TEST_CASE("The frame pool runs every index once and waits for all of them",
          "[framepool]") {
  FramePool pool(3);
  CHECK(pool.GetThreadCount() == 4);
  for (std::size_t count : {0u, 1u, 7u, 100u, 4096u, 10001u}) {
    for (std::size_t min_range : {0u, 1u, 64u, 1000u}) {
      CAPTURE(count, min_range);
      std::vector<int> calls(count, 0);
      std::vector<int> finished(count, 0);
      pool.ParallelFor(count, min_range,
                       [&](std::size_t begin, std::size_t end) {
                         for (std::size_t i = begin; i < end; ++i) {
                           ++calls[i];
                         }
                         // The caller must wait for slow ranges too
                         std::this_thread::sleep_for(
                             std::chrono::milliseconds(begin == 0 ? 0 : 2));
                         for (std::size_t i = begin; i < end; ++i) {
                           finished[i] = 1;
                         }
                       });
      CHECK(std::all_of(calls.begin(), calls.end(),
                        [](int n) { return n == 1; }));
      CHECK(std::all_of(finished.begin(), finished.end(),
                        [](int n) { return n == 1; }));
    }
  }
}

TEST_CASE("The frame pool splits a loop into a few contiguous ranges",
          "[framepool]") {
  FramePool pool(3);
  SECTION("Large loops: a few ranges per thread, adjacent, of similar size") {
    auto ranges = Ranges(pool, 10001, 100);
    REQUIRE(ranges.size() == 16);
    CHECK(ranges.front().first == 0);
    CHECK(ranges.back().second == 10001);
    for (std::size_t r = 0; r < ranges.size(); ++r) {
      CHECK(ranges[r].second - ranges[r].first >= 625);
      if (r > 0) {
        CHECK(ranges[r].first == ranges[r - 1].second);
      }
    }
  }
  SECTION("Small loops: fewer ranges, each at least of the minimum size") {
    auto ranges = Ranges(pool, 2500, 1000);
    REQUIRE(ranges.size() == 2);
    CHECK(ranges[0] == std::make_pair(std::size_t{0}, std::size_t{1250}));
    CHECK(ranges[1] == std::make_pair(std::size_t{1250}, std::size_t{2500}));
    CHECK(Ranges(pool, 999, 1000).size() == 1);
  }
  SECTION("The same loop is split the same way every time") {
    auto first = Ranges(pool, 5000, 10);
    for (int i = 0; i < 50; ++i) {
      CHECK(Ranges(pool, 5000, 10) == first);
    }
  }
  SECTION("Without workers the calling thread does everything") {
    FramePool alone(0);
    CHECK(alone.GetThreadCount() == 1);
    CHECK(Ranges(alone, 5000, 10) ==
          std::vector<std::pair<std::size_t, std::size_t>>{{0, 5000}});
  }
}

TEST_CASE("The frame pool runs the ranges on several threads", "[framepool]") {
  FramePool pool(3);
  std::mutex mutex;
  std::set<std::thread::id> threads;
  pool.ParallelFor(4, 1, [&](std::size_t, std::size_t) {
    {
      std::lock_guard<std::mutex> lock(mutex);
      threads.insert(std::this_thread::get_id());
    }
    // Long enough for the workers to wake up even on a busy machine
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  });
  CHECK(threads.size() >= 2);
}

TEST_CASE("A busy frame pool runs a call on the calling thread",
          "[framepool]") {
  FramePool pool(3);
  SECTION("A call from inside a range does not wait for itself") {
    std::atomic<int> inner_calls{0};
    std::atomic<bool> same_thread{true};
    pool.ParallelFor(4, 1, [&](std::size_t, std::size_t) {
      const std::thread::id outer = std::this_thread::get_id();
      pool.ParallelFor(100, 1, [&](std::size_t begin, std::size_t end) {
        inner_calls += static_cast<int>(end - begin);
        if (std::this_thread::get_id() != outer) {
          same_thread = false;
        }
      });
    });
    CHECK(inner_calls == 400);
    CHECK(same_thread);
  }
  SECTION("Calls from several threads at the same time") {
    std::vector<std::thread> callers;
    std::atomic<int> wrong{0};
    for (int t = 0; t < 3; ++t) {
      callers.emplace_back([&pool, &wrong] {
        for (int call = 0; call < 200; ++call) {
          std::vector<int> calls(1000, 0);
          pool.ParallelFor(calls.size(), 10,
                           [&](std::size_t begin, std::size_t end) {
                             for (std::size_t i = begin; i < end; ++i) {
                               ++calls[i];
                             }
                           });
          if (std::count(calls.begin(), calls.end(), 1) != 1000) {
            ++wrong;
          }
        }
      });
    }
    for (std::thread& caller : callers) {
      caller.join();
    }
    CHECK(wrong == 0);
  }
}

TEST_CASE("Skin and fur are the same on one thread as on several",
          "[framepool][fur]") {
  // A body of many vertices (more than one range) that moves with 3 bones
  std::mt19937 generator(7);
  std::uniform_real_distribution<float> random(-1.0f, 1.0f);
  SkinnedModel model;
  const std::size_t count = 20000;
  for (std::size_t i = 0; i < count; ++i) {
    vec3 p(random(generator), random(generator), random(generator));
    model.positions.push_back(p);
    model.normals.push_back(glm::normalize(p + vec3(0.0f, 0.0f, 0.01f)));
    int bone = static_cast<int>(i % 3);
    float w = 0.5f + 0.5f * std::abs(random(generator));
    model.joints.emplace_back(bone, (bone + 1) % 3, 0, 0);
    model.weights.emplace_back(w, 1.0f - w, 0.0f, 0.0f);
  }
  std::vector<vec3> combs(count, vec3(0.0f, 0.0f, -1.0f));
  std::vector<float> lengths(count);
  for (std::size_t i = 0; i < count; ++i) {
    lengths[i] =
        i % 11 == 0 ? 0.0f : 0.05f + 0.05f * std::abs(random(generator));
  }
  Environment environment;
  environment.wind = vec3(3.0f, 0.0f, 1.0f);
  environment.has_ground = true;
  environment.ground_point = vec3(0.0f, -0.8f, 0.0f);
  environment.spheres.push_back({vec3(0.9f, 0.0f, 0.0f), 0.4f});

  // The same motion twice: on all threads of the shared pool and on one
  GuideHairs parallel, serial;
  std::vector<vec3> positions[2], normals[2], directions[2];
  for (int frame = 0; frame < 20; ++frame) {
    float t = static_cast<float>(frame) / 60.0f;
    std::vector<glm::mat4> skin = {
        glm::translate(glm::mat4(1.0f), vec3(2.0f * t * t, 0.0f, 0.0f)),
        glm::rotate(glm::mat4(1.0f), 3.0f * t, vec3(0.0f, 1.0f, 0.0f)),
        glm::scale(glm::mat4(1.0f), vec3(1.0f + t))};
    environment.time = t;
    model.Skin(skin, positions[0], normals[0], &combs, &directions[0]);
    OnOneThread([&] {
      model.Skin(skin, positions[1], normals[1], &combs, &directions[1]);
    });
    REQUIRE(SameBits(positions[0], positions[1]));
    REQUIRE(SameBits(normals[0], normals[1]));
    REQUIRE(SameBits(directions[0], directions[1]));

    if (frame == 10) {
      parallel.AddImpulse(vec3(0.0f), vec3(0.0f, 2.0f, 0.0f), 0.5f);
      serial.AddImpulse(vec3(0.0f), vec3(0.0f, 2.0f, 0.0f), 0.5f);
    }
    parallel.Update(1.0f / 60.0f, positions[0], normals[0], lengths,
                    environment);
    OnOneThread([&] {
      serial.Update(1.0f / 60.0f, positions[1], normals[1], lengths,
                    environment);
    });
    REQUIRE(SameBits(parallel.GetOffsets(), serial.GetOffsets()));
  }
  // The fur really moved
  CHECK(glm::length(parallel.GetOffsets()[1]) > 0.01f);
}
