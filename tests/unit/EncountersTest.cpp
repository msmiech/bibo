#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <set>
#include <vector>

#include "Scene/Encounters.hpp"

using bibo::scene::Effects;
using bibo::scene::Encounters;
using bibo::scene::Happening;
using glm::vec2;
using glm::vec3;
using Kind = Encounters::Kind;
using Type = Happening::Type;

namespace {
const float kFrame = 1.0f / 30.0f;

/**
 * A flat island (x < 0) with a honeycomb and the sea beside it
 */
struct Roaming {
  bool has_land = true, has_sea = true, has_honey = true;
  vec3 honeycomb = vec3(-60.0f, 1.4f, 0.0f);
  Encounters encounters;
  Encounters::Situation bear;
  Effects effects;
  std::vector<Happening> happenings;

  explicit Roaming(std::uint32_t seed = 3u) : encounters(MakeIsland(), seed) {
    bear.bear = vec3(-10.0f, 1.0f, 0.0f);
  }
  Roaming(const Roaming&) = delete;
  Roaming& operator=(const Roaming&) = delete;

  Encounters::Island MakeIsland() {
    return {.walkable =
                [this](vec2 at, float& height) {
                  height = 0.0f;
                  return has_land && at.x < 0.0f;
                },
            .surface = [](vec2) { return 0.0f; },
            .deep_water = [this](vec2 at) { return has_sea && at.x > 20.0f; },
            .sight = [](vec3, vec3) { return true; },
            .honeycomb =
                [this](vec3, vec3& found) {
                  found = honeycomb;
                  return has_honey;
                }};
  }
  void Run(float seconds) {
    for (float time = 0.0f; time < seconds - 1e-4f; time += kFrame) {
      encounters.Update(kFrame, bear, effects, happenings);
      effects.Update(kFrame);
    }
  }
  bool Start(Kind kind) { return encounters.Start(kind, bear, happenings); }
  long Count(Type type) const {
    return std::ranges::count_if(
        happenings, [type](const Happening& h) { return h.type == type; });
  }
  /**
   * @return The kinds that came one after the other
   */
  std::vector<Kind> Watch(float seconds) {
    std::vector<Kind> kinds;
    Kind last = Kind::kNone;
    for (float time = 0.0f; time < seconds; time += kFrame) {
      Run(kFrame);
      if (encounters.GetKind() != last && last == Kind::kNone) {
        kinds.push_back(encounters.GetKind());
      }
      last = encounters.GetKind();
    }
    return kinds;
  }
};
}  // namespace

TEST_CASE("Something happens from time to time, the same for the same seed",
          "[encounters]") {
  Roaming first(3u), second(3u);
  CHECK(first.Watch(Encounters::kFirst - 1.0f).empty());
  const std::vector<Kind> kinds = first.Watch(20.0f * 60.0f);
  second.Run(Encounters::kFirst - 1.0f);
  CHECK(second.Watch(20.0f * 60.0f) == kinds);
  // All of them, never the same one twice in a row
  CHECK(kinds.size() >= 7);
  CHECK(std::set<Kind>(kinds.begin(), kinds.end()).size() ==
        static_cast<std::size_t>(Encounters::kKindCount));
  CHECK(std::ranges::adjacent_find(kinds) == kinds.end());
  // After a reset it begins again like at first
  first.encounters.Reset();
  first.Run(Encounters::kFirst - 1.0f);
  CHECK(first.Watch(20.0f * 60.0f) == kinds);
}

TEST_CASE("Nothing begins during a quest", "[encounters]") {
  Roaming island;
  island.bear.roaming = false;
  CHECK(island.Watch(10.0f * 60.0f).empty());
}

TEST_CASE("Only what fits where the bear is", "[encounters]") {
  Roaming island;
  island.has_land = island.has_honey = false;
  const std::vector<Kind> kinds = island.Watch(6.0f * 60.0f);
  REQUIRE_FALSE(kinds.empty());
  for (Kind kind : kinds) {
    CHECK(kind == Kind::kWhale);
  }
  island.has_sea = false;
  CHECK_FALSE(island.Start(Kind::kWhale));
  CHECK_FALSE(island.Start(Kind::kStar));
  CHECK_FALSE(island.Start(Kind::kFireflies));
}

TEST_CASE("A star falls and waits for the bear", "[encounters]") {
  Roaming island;
  island.bear.heading = vec3(-1.0f, 0.0f, 0.0f);
  REQUIRE(island.Start(Kind::kStar));
  CHECK(island.Count(Type::kStarFalls) == 1);
  CHECK(island.encounters.GetPosition().y > 50.0f);
  CHECK_FALSE(island.encounters.HasLanded());
  island.Run(Encounters::kStarFall + 0.1f);
  REQUIRE(island.encounters.HasLanded());
  CHECK(island.Count(Type::kStarLands) == 1);
  const vec3 star = island.encounters.GetPosition();
  const float away = glm::distance(star, island.bear.bear);
  CHECK(away > Encounters::kStarMinDistance - 1.0f);
  CHECK(away < Encounters::kStarMaxDistance + 1.0f);
  CHECK(star.x < island.bear.bear.x);  // ahead of it

  SECTION("The bear finds it") {
    island.bear.bear = star;
    island.Run(kFrame);
    CHECK(island.Count(Type::kStarFound) == 1);
    CHECK(island.encounters.GetKind() == Kind::kNone);
  }
  SECTION("Not while the bear tumbles") {
    island.bear.bear = star;
    island.bear.roaming = false;
    island.Run(1.0f);
    CHECK(island.Count(Type::kStarFound) == 0);
    CHECK(island.encounters.GetKind() == Kind::kStar);
  }
  SECTION("It goes out") {
    const float left = island.encounters.GetStarTimeLeft();
    CHECK(left > 0.9f * Encounters::kStarTime);
    island.Run(left + 0.1f);
    CHECK(island.encounters.GetKind() == Kind::kNone);
    CHECK(island.Count(Type::kStarFound) == 0);
  }
}

TEST_CASE("The fireflies lead the bear to a honeycomb", "[encounters]") {
  Roaming island;
  REQUIRE(island.Start(Kind::kFireflies));
  // They wait for the bear
  island.Run(10.0f);
  CHECK(glm::distance(island.encounters.GetPosition(), island.bear.bear) <
        Encounters::kFireflyLead + 2.0f);

  SECTION("The bear follows them") {
    for (int i = 0; i < 20 * 30 && island.bear.bear.x > -59.0f; ++i) {
      const vec3 way = island.encounters.GetPosition() - island.bear.bear;
      const vec3 flat(way.x, 0.0f, way.z);
      if (glm::length(flat) > 1.0f) {
        island.bear.bear += glm::normalize(flat) * 9.0f * kFrame;
      }
      island.Run(kFrame);
    }
    CHECK(glm::distance(island.bear.bear, island.honeycomb) < 3.0f);
    CHECK(island.Count(Type::kFireflies) == 1);
    island.has_honey = false;  // the bear collects it
    island.Run(kFrame);
    CHECK(island.encounters.GetKind() == Kind::kNone);
    REQUIRE(island.Count(Type::kFireflies) == 2);
    CHECK(island.happenings.back().index == 1);
  }
  SECTION("The bear finds the honey of another one") {
    island.has_honey = false;
    island.Run(kFrame);
    CHECK(island.encounters.GetKind() == Kind::kNone);
    CHECK(island.Count(Type::kFireflies) == 1);
  }
  SECTION("They give up") {
    island.Run(Encounters::kFireflyTime);
    CHECK(island.encounters.GetKind() == Kind::kNone);
  }
}

TEST_CASE("A whale comes up, blows and dives", "[encounters]") {
  Roaming island;
  REQUIRE(island.Start(Kind::kWhale));
  CHECK(island.encounters.GetWhaleRise() == 0.0f);
  const vec3 place = island.encounters.GetPosition();
  CHECK(place.x > 20.0f);
  island.Run(4.0f);
  CHECK(island.encounters.GetWhaleRise() > 0.99f);
  CHECK(island.encounters.GetWhalePitch() == 0.0f);
  CHECK(island.Count(Type::kWhale) == 1);
  CHECK_FALSE(island.effects.GetParticles().empty());
  island.Run(Encounters::kWhaleTime - 4.5f);
  CHECK(island.encounters.GetWhaleRise() < 0.2f);
  CHECK(island.encounters.GetWhalePitch() > 0.5f);
  island.Run(1.0f);
  CHECK(island.encounters.GetKind() == Kind::kNone);
  CHECK(island.Count(Type::kWhale) == 1);
}
