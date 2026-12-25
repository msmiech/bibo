#include "Ambience.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "../Util/Math.hpp"

namespace bibo::scene {

using glm::vec2;
using glm::vec3;

namespace {
const float kFlySpeed = 1.5f, kFleeSpeed = 4.0f;  // m/s
const float kFlapRate = 17.0f;
const float kButterflyScale = 0.17f;
const float kLeafInterval = 0.55f, kLeafRange = 13.0f;
}  // namespace

Ambience::Ambience(Island island, std::uint32_t seed)
    : island_(std::move(island)), random_(seed), butterflies_(kButterflyCount) {
  for (std::size_t i = 0; i < butterflies_.size(); ++i) {
    butterflies_[i].blue = i % 3 == 2;
  }
}

void Ambience::Place(Butterfly& butterfly, vec3 bear) {
  butterfly.scale = 0.0f;
  const float angle = math::Uniform(random_, 0.0f, math::kTau);
  const float away = math::Uniform(random_, 0.35f, 0.9f) * kRange;
  const vec2 at =
      math::Flat(bear) + away * vec2(std::cos(angle), std::sin(angle));
  float height;
  if (island_.land(at, height)) {
    butterfly.position = vec3(at.x, height + 1.0f, at.y);
    butterfly.yaw = math::Uniform(random_, 0.0f, math::kTau);
    butterfly.scale = 0.01f;  // it grows, so that it does not pop up
  }
}

void Ambience::Update(float time_delta, vec3 bear, Effects& effects) {
  if (time_delta <= 0.0f) {
    return;
  }
  time_ += time_delta;
  for (std::size_t i = 0; i < butterflies_.size(); ++i) {
    Butterfly& butterfly = butterflies_[i];
    const vec2 offset = math::Flat(butterfly.position) - math::Flat(bear);
    const float away = length(offset);
    float height = 0.0f;
    if (butterfly.scale <= 0.0f || away > kRange ||
        !island_.land(math::Flat(butterfly.position), height)) {
      Place(butterfly, bear);
      continue;
    }
    const float n = static_cast<float>(i);
    float speed = kFlySpeed;
    if (away < kShyness && away > 1e-3f) {
      speed = kFleeSpeed;
      const float wanted = std::atan2(offset.x, offset.y);
      butterfly.yaw += math::WrapAngle(wanted - butterfly.yaw) *
                       math::SmoothingFactor(0.12f, time_delta);
    } else {
      // It flutters around in curves that never repeat
      butterfly.yaw += time_delta * 2.4f *
                       (std::sin(1.3f * time_ + 2.0f * n) +
                        std::sin(2.9f * time_ + 5.0f * n));
    }
    butterfly.position +=
        vec3(std::sin(butterfly.yaw), 0.0f, std::cos(butterfly.yaw)) *
        (speed * time_delta);
    const float wanted_height = height + 1.1f +
                                0.5f * std::sin(0.9f * time_ + n) +
                                0.18f * std::sin(7.0f * time_ + 3.0f * n);
    butterfly.position.y =
        math::Approach(butterfly.position.y, wanted_height, 0.12f, time_delta);
    butterfly.flap = 0.35f + 0.85f * std::sin(kFlapRate * time_ + 1.7f * n);
    butterfly.scale =
        math::Approach(butterfly.scale, kButterflyScale, 0.3f, time_delta);
  }

  leaf_time_ += time_delta;
  if (leaf_time_ > kLeafInterval) {
    leaf_time_ = 0.0f;
    const vec2 at = math::Flat(bear) +
                    vec2(math::Uniform(random_, -kLeafRange, kLeafRange),
                         math::Uniform(random_, -kLeafRange, kLeafRange));
    const float lot = math::Random01(random_);
    float height;
    if (island_.land(at, height) && lot < island_.forest(at)) {
      Effects::Particle leaf;
      leaf.shape = Effects::Shape::kLeaf;
      leaf.position =
          vec3(at.x, height + math::Uniform(random_, 3.5f, 7.0f), at.y);
      leaf.velocity = vec3(math::Uniform(random_, 0.4f, 1.2f), -0.9f,
                           math::Uniform(random_, -0.4f, 0.6f));
      const vec3 colors[] = {vec3(0.5f, 0.2f, 0.03f), vec3(0.45f, 0.32f, 0.05f),
                             vec3(0.2f, 0.26f, 0.05f)};
      leaf.color = colors[random_() % 3];
      leaf.start_size = leaf.end_size = 0.09f;
      leaf.spin = math::Uniform(random_, 1.5f, 3.5f);
      leaf.lifetime = 7.0f;
      leaf.floor = height + 0.03f;
      effects.Add(leaf);
    }
  }
}

}  // namespace bibo::scene
