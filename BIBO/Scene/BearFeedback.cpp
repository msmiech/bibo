#include "BearFeedback.hpp"

#include <algorithm>
#include <cmath>

#include "../Util/Math.hpp"

namespace bibo::scene {

using glm::vec3;
using Type = Happening::Type;

namespace {
const vec3 kEarth(0.28f, 0.2f, 0.13f);
// Shorter hops (e.g. over a bump) are no jumps and landings
const float kMinAirTime = 0.12f;
// A jump begins at least this fast upwards (m/s)
const float kJumpSpeed = 5.0f;
// Wading: the paws are at least this deep in the water
const float kWading = 0.08f;
const float kFullSpeed = 10.0f;
// The stars that circle around its head
const float kStarInterval = 0.09f, kStarRadius = 0.75f, kStarRate = 5.0f;
const vec3 kStarColor(1.0f, 0.75f, 0.15f);
}  // namespace

vec3 BearFeedback::ColorAt(vec3 position) const {
  return ground_color_ ? ground_color_(position) : kEarth;
}

void BearFeedback::Reset() {
  started_ = false;
  air_time_ = fall_speed_ = walked_ = stroke_time_ = star_time_ = 0.0f;
}

void BearFeedback::Update(float time_delta, const State& state,
                          Effects& effects,
                          std::vector<Happening>& happenings) {
  if (time_delta <= 0.0f) {
    return;
  }
  if (!started_) {
    started_ = true;
    last_ = state;
  }
  const float speed = glm::length(math::Flat(state.velocity));
  const vec3 surface =
      state.paws + math::kUp * std::max(state.water_depth, 0.0f);

  if (state.airborne) {
    if (!last_.airborne && state.velocity.y > kJumpSpeed) {
      happenings.push_back({Type::kJump});
      if (last_.swimming || state.water_depth > kWading) {
        effects.Spray(surface, 0.3f);
      } else {
        effects.Dust(last_.paws, ColorAt(last_.paws), 0.25f);
      }
    }
    air_time_ += time_delta;
    fall_speed_ = std::max(fall_speed_, -state.velocity.y);
  } else {
    if (last_.airborne && !state.knocked_over && air_time_ > kMinAirTime &&
        fall_speed_ > kMinLandingSpeed) {
      const float strength =
          std::clamp((fall_speed_ - kMinLandingSpeed) /
                         (kHardLandingSpeed - kMinLandingSpeed),
                     0.0f, 1.0f);
      if (state.swimming || state.water_depth > kWading) {
        // The scene plays the splash of the bear that falls into deep water
        effects.Spray(surface, 0.4f + 0.6f * strength);
      } else {
        happenings.push_back({Type::kLanding, 0.3f + 0.7f * strength});
        const vec3 color = ColorAt(state.paws);
        effects.Dust(state.paws, color, 0.3f + 0.7f * strength);
      }
    }
    air_time_ = fall_speed_ = 0.0f;
  }

  // Steps: by the distance, not by the time
  if (!state.airborne && !state.swimming && !state.knocked_over &&
      speed > kMinStepSpeed) {
    walked_ += speed * time_delta;
    if (walked_ >= kStride) {
      walked_ = std::fmod(walked_, kStride);
      const float strength = std::min(speed / kFullSpeed, 1.0f);
      happenings.push_back({Type::kStep, strength});
      if (state.water_depth > kWading) {
        effects.Spray(surface, 0.1f + 0.15f * strength);
      } else if (strength > 0.6f) {
        effects.Dust(state.paws, ColorAt(state.paws), 0.08f * strength);
      }
    }
  } else {
    walked_ = 0.0f;
  }

  // Strokes, while it swims somewhere
  if (state.swimming && speed > 1.0f) {
    stroke_time_ += time_delta;
    if (stroke_time_ >= kStrokeTime) {
      stroke_time_ = 0.0f;
      happenings.push_back({Type::kStroke, std::min(speed / 4.0f, 1.0f)});
      const vec3 ahead = state.velocity / speed;
      effects.Spray(surface + vec3(ahead.x, 0.0f, ahead.z) * 0.8f, 0.08f);
    }
  } else {
    stroke_time_ = 0.5f * kStrokeTime;
  }

  // It sees stars
  if (state.knocked_over) {
    if (!last_.knocked_over) {
      happenings.push_back({Type::kKnockedOver});
      effects.Burst(state.head, kStarColor, 10, 4.0f);
      star_time_ = 0.0f;
    }
    star_angle_ += kStarRate * time_delta;
    star_time_ += time_delta;
    if (star_time_ > kStarInterval) {
      star_time_ = 0.0f;
      for (float half : {0.0f, math::kPi}) {
        Effects::Particle star;
        star.shape = Effects::Shape::kStar;
        star.position =
            state.head + vec3(kStarRadius * std::cos(star_angle_ + half), 0.65f,
                              kStarRadius * std::sin(star_angle_ + half));
        star.color = kStarColor;
        star.glow = 0.7f;
        star.start_size = 0.17f;
        star.end_size = 0.05f;
        star.lifetime = 0.45f;
        effects.Add(star);
      }
    }
  }
  last_ = state;
}

}  // namespace bibo::scene
