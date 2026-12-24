#include "TrunkFinder.hpp"

#include <cmath>

#include "../Util/Math.hpp"

namespace bibo::scene {

using glm::vec2;
using glm::vec3;
using math::Flat;

namespace {
// It looks this far, in this many directions, with a sphere this large at this
// height
const float kReach = 6.5f, kProbeRadius = 0.6f, kProbeHeight = 1.3f;
const int kDirections = 16;
// Nothing closer than this (it needs a few steps)
const float kMinDistance = 0.5f;
// A trunk is this thick (radius) at the lower height, and still there and in
// the same place at the upper one
const float kMinRadius = 0.1f, kMaxRadius = 0.6f;
const float kLowHeight = 1.2f, kHighHeight = 3.4f, kMaxLean = 0.2f;

/**
 * The middle of something round at a height, seen from both sides
 * @param at A point close to it, inwards: direction to its middle
 */
bool Measure(const physics::PhysicsWorld& physics, vec2 at, vec2 inwards,
             float height, vec2& middle, float& radius) {
  physics::RayHit hit;
  auto cast = [&](vec2 origin, vec2 ray) {
    return physics.CastRay(vec3(origin.x, height, origin.y),
                           vec3(ray.x, 0.0f, ray.y), hit, true);
  };
  if (!cast(at - inwards, 3.0f * inwards)) {
    return false;
  }
  // Straight through its middle, and back from the other side
  const vec2 entry = Flat(hit.position), normal = Flat(hit.normal);
  if (glm::length(normal) < 0.9f) {
    return false;  // a slope
  }
  const vec2 through = -2.0f * glm::normalize(normal);
  if (!cast(entry + through, -through)) {
    return false;
  }
  const vec2 exit = Flat(hit.position);
  middle = 0.5f * (entry + exit);
  radius = 0.5f * glm::distance(entry, exit);
  return radius > kMinRadius && radius < kMaxRadius;
}
}  // namespace

bool FindTrunk(const physics::PhysicsWorld& physics,
               const std::function<float(glm::vec2 position)>& ground,
               glm::vec3 from, glm::vec3 threat, Trunk& trunk) {
  const vec2 here = Flat(from), away = here - Flat(threat);
  bool found = false;
  float closest = kReach + kProbeRadius;
  for (int i = 0; i < kDirections; ++i) {
    const float angle =
        math::kTau * static_cast<float>(i) / static_cast<float>(kDirections);
    const vec2 direction(std::sin(angle), std::cos(angle));
    physics::RayHit hit;
    if (glm::dot(direction, away) < -0.3f * glm::length(away) ||
        !physics.CastSphere(from + math::kUp * kProbeHeight,
                            kReach * vec3(direction.x, 0.0f, direction.y),
                            kProbeRadius, hit, true)) {
      continue;
    }
    const vec2 bark = Flat(hit.position);
    const float distance = glm::distance(bark, here);
    if (distance >= closest || distance < kMinDistance) {
      continue;
    }
    const vec2 inwards = (bark - here) / distance;
    const float foot = ground(bark);
    vec2 low, high;
    float radius, high_radius;
    if (Measure(physics, bark, inwards, foot + kLowHeight, low, radius) &&
        Measure(physics, bark, inwards, foot + kHighHeight, high,
                high_radius) &&
        glm::distance(low, high) < kMaxLean) {
      found = true;
      closest = distance;
      trunk.base = vec3(low.x, ground(low), low.y);
      trunk.radius = radius;
      trunk.height = kHighHeight;
    }
  }
  return found;
}

}  // namespace bibo::scene
