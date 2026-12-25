#include "Places.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "../Util/Math.hpp"
#include "../World/Landmarks.hpp"
#include "../World/Noise.hpp"
#include "../World/Vegetation.hpp"
#include "../World/WorldGenerator.hpp"
#include "Honeycombs.hpp"

namespace bibo::scene::places {

using glm::vec2;
using glm::vec3;
using world::WorldGenerator;

namespace {
// How high the honeycombs float above the ground, and the ones the bear has to
// jump for
const float kFloatHeight = 1.4f, kJumpHeight = 4.4f;
// How far they are apart at least
const float kSpacing = 22.0f;
const int kOnTrack = 6;
const float kPathSpacing = 45.0f;
const std::uint32_t kSeed = 40913u;

// The ice floes: how far off the coast, how large, how deep the water is under
// them (under the sea level)
const float kFloeNear = 26.0f, kFloeFar = 46.0f, kLastFloe = 74.0f;
const float kFloeMinRadius = 7.0f, kFloeMaxRadius = 10.0f;
const float kFloeDepth = 3.0f;

/**
 * Collects places for honeycombs that are apart from each other
 */
class SpotFinder {
 public:
  explicit SpotFinder(const WorldGenerator& world) : world_(world) {}

  bool Add(vec2 position, float height, float spacing = kSpacing) {
    if (IsFull() || !IsWalkable(world_, position)) {
      return false;
    }
    for (const vec3& spot : spots_) {
      if (distance(math::Flat(spot), position) < spacing) {
        return false;
      }
    }
    spots_.push_back(
        vec3(position.x, world_.Height(position) + height, position.y));
    return true;
  }
  bool IsFull() const {
    return spots_.size() >= static_cast<std::size_t>(Honeycombs::kCount);
  }
  std::vector<vec3> Take() { return std::move(spots_); }

 private:
  const WorldGenerator& world_;
  std::vector<vec3> spots_;
};
}  // namespace

bool IsWalkable(const WorldGenerator& world, vec2 position) {
  const float height = world.Height(position);
  if (height < world.GetSeaLevel() + 0.4f ||
      world.CaveRoofTop(position) > -1000.0f) {
    return false;
  }
  for (const world::KeepClear& object : world.GetKeepClear()) {
    if (distance(math::Flat(object.center), position) < object.radius + 1.0f) {
      return false;
    }
  }
  for (vec2 step : {vec2(1.0f, 0.0f), vec2(-1.0f, 0.0f), vec2(0.0f, 1.0f),
                    vec2(0.0f, -1.0f)}) {
    if (std::abs(world.Height(position + step) - height) > 0.6f) {
      return false;
    }
  }
  return true;
}

bool HasSight(const WorldGenerator& world, vec3 from, vec3 to) {
  const int steps = std::max(2, static_cast<int>(distance(from, to) / 2.5f));
  for (int i = 1; i < steps; ++i) {
    const vec3 point =
        glm::mix(from, to, static_cast<float>(i) / static_cast<float>(steps));
    if (world.Height(math::Flat(point)) > point.y) {
      return false;
    }
  }
  return true;
}

std::vector<vec3> FindHoneycombs(const WorldGenerator& world) {
  SpotFinder finder(world);
  const world::Landmarks& landmarks = world.GetLandmarks();
  // At the places worth going to, beside their middle (where the props are)
  for (const world::PointOfInterest& point : landmarks.GetPointsOfInterest()) {
    const vec2 middle = math::Flat(point.position);
    for (int turn = 0; turn < 8; ++turn) {
      const float angle = math::kTau * static_cast<float>(turn) / 8.0f + 0.7f;
      if (finder.Add(middle + vec2(std::cos(angle), std::sin(angle)) *
                                  std::min(0.6f * point.radius, 6.0f),
                     kFloatHeight)) {
        break;
      }
    }
  }
  // Beside the trail of the race track, every other one for a jump
  const world::TrackPath& track = world.GetPath();
  for (int i = 0; i < kOnTrack; ++i) {
    for (int step = 0; step < 12; ++step) {
      const world::TrackPath::Sample sample =
          track.At(track.GetLength() * (static_cast<float>(i) + 0.5f) /
                       static_cast<float>(kOnTrack) +
                   3.0f * static_cast<float>(step));
      const vec2 right(-sample.tangent.y, sample.tangent.x);
      const float side = (i + step) % 2 == 0 ? 1.0f : -1.0f;
      const vec2 at =
          math::Flat(sample.position) +
          right * (sample.trail_offset +
                   side * (world::TrackPath::kTrailHalfWidth + 0.8f));
      if (finder.Add(at, i % 2 == 0 ? kFloatHeight : kJumpHeight)) {
        break;
      }
    }
  }
  // Along the foot paths
  for (const world::FootPath& path : landmarks.GetPaths()) {
    float walked = 0.5f * kPathSpacing;
    for (std::size_t i = 1; i < path.points.size(); ++i) {
      walked += distance(path.points[i], path.points[i - 1]);
      if (walked >= kPathSpacing &&
          finder.Add(math::Flat(path.points[i]), kFloatHeight)) {
        walked = 0.0f;
      }
    }
  }
  // The rest in the forest, off the paths
  world::noise::Random random(kSeed);
  const world::Box bounds = world.GetBounds();
  for (int attempt = 0; attempt < 6000 && !finder.IsFull(); ++attempt) {
    const vec2 at(random.Range(bounds.minimum.x, bounds.maximum.x),
                  random.Range(bounds.minimum.z, bounds.maximum.z));
    if (IsWalkable(world, at) && world::ForestDensity(world, at) > 0.3f) {
      finder.Add(at, kFloatHeight, 1.5f * kSpacing);
    }
  }
  return finder.Take();
}

std::vector<Floe> FindFloes(const WorldGenerator& world, int count) {
  std::vector<Floe> floes;
  world::noise::Random random(kSeed + 1u);
  const world::Box bounds = world.GetBounds();
  const float outside =
      0.75f * distance(math::Flat(bounds.minimum), math::Flat(bounds.maximum));
  const float first = random.Range(0.0f, math::kTau);
  for (int i = 0; i < count; ++i) {
    const bool last = i == count - 1;
    // A few tries, a floe must not be close to another part of the coast
    for (int attempt = 0; attempt < 12; ++attempt) {
      const float angle =
          first + math::kTau *
                      (static_cast<float>(i) + random.Range(-0.25f, 0.25f)) /
                      static_cast<float>(count);
      const vec2 out(std::cos(angle), std::sin(angle));
      // From the open sea towards the island until there is land
      float coast = outside;
      while (coast > 0.0f && world.Height(world.GetCenter() + out * coast) <
                                 world.GetSeaLevel()) {
        coast -= 2.0f;
      }
      Floe floe;
      floe.radius = random.Range(kFloeMinRadius, kFloeMaxRadius);
      floe.yaw = random.Range(0.0f, math::kTau);
      floe.to_coast = -out;
      const float away = last ? kLastFloe : random.Range(kFloeNear, kFloeFar);
      const vec2 at = world.GetCenter() + out * (coast + away);
      floe.center = vec3(at.x, world.GetSeaLevel(), at.y);
      bool clear = true;
      for (int side = 0; side < 12 && clear; ++side) {
        const float turn = math::kTau * static_cast<float>(side) / 12.0f;
        const vec2 around(std::cos(turn), std::sin(turn));
        clear = world.Height(at + around * (floe.radius + 6.0f)) <
                world.GetSeaLevel() - kFloeDepth;
      }
      if (clear) {
        floes.push_back(floe);
        break;
      }
    }
  }
  return floes;
}

}  // namespace bibo::scene::places
