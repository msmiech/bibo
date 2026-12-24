#include "TrunkClimb.hpp"

#include <algorithm>
#include <cmath>

#include "../Util/Math.hpp"

namespace bibo::scene {

using math::Approach;
using math::kPi;
using math::kUp;
using math::WrapAngle;

namespace {
glm::vec3 Outwards(float angle) {
  return glm::vec3(std::sin(angle), 0.0f, std::cos(angle));
}
}  // namespace

void TrunkClimb::Start(const Trunk& trunk, glm::vec3 from, float height) {
  trunk_ = trunk;
  glm::vec3 out = from - trunk.base;
  angle_ = std::atan2(out.x, out.z);
  height_ = 0.0f;
  top_ = std::min(height, trunk.height);
  heading_ = 0.0f;
  descending_ = false;
}

void TrunkClimb::Update(float time_delta, glm::vec3 threat, bool descend,
                        const Speeds& speeds) {
  descending_ = descend;
  // Around the trunk, so that it is between it and the bear
  glm::vec3 to_threat = threat - trunk_.base;
  float turn = 0.0f;
  if (!descend) {
    turn = WrapAngle(std::atan2(-to_threat.x, -to_threat.z) - angle_);
    float step = speeds.around / std::max(trunk_.radius, 0.1f) * time_delta;
    turn = std::abs(turn) > 0.15f ? std::clamp(turn, -step, step) : 0.0f;
    angle_ = WrapAngle(angle_ + turn);
  }
  float climb = descend ? -speeds.down * time_delta
                        : std::min(speeds.up * time_delta, top_ - height_);
  // It turns around before it comes down
  float wanted = descend ? kPi : 0.0f;
  if (!descend && std::abs(turn) > 0.5f * climb) {
    // Along the bark in a slant (+x of the animal is to its left)
    wanted = turn > 0.0f ? -1.1f : 1.1f;
  }
  heading_ = Approach(heading_, wanted, 0.09f, time_delta);
  if (!descend || heading_ > 0.7f * kPi) {
    height_ = std::clamp(height_ + climb, 0.0f, top_);
  }
}

glm::vec3 TrunkClimb::GetPosition() const {
  return trunk_.base + Outwards(angle_) * trunk_.radius + kUp * height_;
}

glm::quat TrunkClimb::GetRotation() const {
  glm::vec3 out = Outwards(angle_);
  // Its left when it looks up the trunk with its back to the outside
  glm::vec3 left = glm::cross(out, kUp);
  glm::quat up_the_trunk = glm::quat_cast(glm::mat3(left, out, kUp));
  return up_the_trunk * glm::angleAxis(heading_, kUp);
}

glm::vec3 TrunkClimb::OntoBark(glm::vec3 point) const {
  glm::vec3 out(point.x - trunk_.base.x, 0.0f, point.z - trunk_.base.z);
  float length = glm::length(out);
  out = length > 1e-4f ? out / length : Outwards(angle_);
  return glm::vec3(trunk_.base.x, point.y, trunk_.base.z) + out * trunk_.radius;
}

}  // namespace bibo::scene
