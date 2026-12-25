#include "RestSpot.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "../Util/Math.hpp"
#include "../World/Chunk.hpp"
#include "../World/Vegetation.hpp"

namespace bibo::scene::rest {

using glm::vec2;

namespace {
// The spots around the saved one: rings this far apart, points on each of them
const float kRing = 3.0f;
const int kPointsOfRing = 8;
const int kDirections = 16;
// The bear itself takes this much room, and the camera wants this much on both
// sides of its view
const float kBearRoom = 1.1f, kViewRoom = 0.6f;
// The ground below the camera is at most this much higher or lower than the one
// below the bear
const float kLevel = 1.6f;
// What it costs: metres in the way, metres away from the saved spot, turned
// around, a slope (per metre)
const float kBlockedCost = 40.0f, kAwayCost = 1.0f, kTurnCost = 1.5f,
            kSlopeCost = 1.0f;

float DistanceToSegment(vec2 point, vec2 from, vec2 to) {
  const vec2 along = to - from;
  const float part =
      std::clamp(dot(point - from, along) / dot(along, along), 0.0f, 1.0f);
  return distance(point, from + part * along);
}

/**
 * How bad the spot is (0: as good as it gets)
 */
float CostOf(const Spot& spot, const std::vector<Obstacle>& obstacles,
             const std::function<bool(vec2, float&)>& ground) {
  float here = 0.0f;
  if (!ground(spot.position, here)) {
    return std::numeric_limits<float>::max();
  }
  float blocked = 0.0f, slope = 0.0f;
  for (const Obstacle& obstacle : obstacles) {
    blocked = std::max(blocked, obstacle.radius + kBearRoom -
                                    distance(obstacle.position, spot.position));
  }
  for (const float swing : {-kViewSwing, 0.0f, kViewSwing}) {
    const vec2 eye =
        spot.position +
        ToCamera(spot.direction, kViewAngle + swing) * kViewDistance;
    for (const Obstacle& obstacle : obstacles) {
      blocked = std::max(blocked, obstacle.radius + kViewRoom -
                                      DistanceToSegment(obstacle.position,
                                                        spot.position, eye));
    }
    float there = here;
    ground(eye, there);  // the camera may be above the sea
    slope = std::max(slope, std::abs(there - here));
  }
  blocked = std::max(blocked, slope - kLevel);
  return kBlockedCost * blocked + kSlopeCost * slope;
}
}  // namespace

vec2 ToCamera(vec2 direction, float angle) {
  const vec2 right(-direction.y, direction.x);
  return direction * std::cos(angle) + right * std::sin(angle);
}

Spot Find(Spot saved, const std::vector<Obstacle>& obstacles,
          const std::function<bool(vec2, float&)>& ground) {
  Spot best = saved;
  float best_cost = std::numeric_limits<float>::max();
  auto consider = [&](vec2 position, float away) {
    for (int i = 0; i < kDirections; ++i) {
      const float turned =
          math::kTau * static_cast<float>(i) / static_cast<float>(kDirections);
      Spot spot;
      spot.position = position;
      spot.direction = ToCamera(saved.direction, turned);
      const float cost = CostOf(spot, obstacles, ground) + kAwayCost * away +
                         kTurnCost * (1.0f - std::cos(turned));
      if (cost < best_cost) {
        best = spot;
        best_cost = cost;
      }
    }
  };
  consider(saved.position, 0.0f);
  for (float away = kRing; away <= kSearchRadius; away += kRing) {
    for (int i = 0; i < kPointsOfRing; ++i) {
      const float angle = math::kTau * static_cast<float>(i) /
                          static_cast<float>(kPointsOfRing);
      consider(saved.position + away * vec2(std::cos(angle), std::sin(angle)),
               away);
    }
  }
  return best;
}

std::vector<Obstacle> FindObstacles(const world::WorldGenerator& world,
                                    vec2 position) {
  // The branches of the largest trees reach this far
  const float reach = kSearchRadius + kViewDistance + 6.0f;
  const glm::ivec2 low(glm::floor((position - reach) / world::kChunkSize));
  const glm::ivec2 high(glm::floor((position + reach) / world::kChunkSize));
  std::vector<Obstacle> result;
  for (int z = low.y; z <= high.y; ++z) {
    for (int x = low.x; x <= high.x; ++x) {
      for (const world::Instance& instance :
           world::Scatter(world, {x, z}, world::Layer::kLarge)) {
        Obstacle obstacle;
        obstacle.position =
            vec2(instance.position_scale.x, instance.position_scale.z);
        obstacle.radius =
            instance.position_scale.w * world::ModelRadius(instance.GetModel());
        if (distance(obstacle.position, position) < reach) {
          result.push_back(obstacle);
        }
      }
    }
  }
  return result;
}

}  // namespace bibo::scene::rest
