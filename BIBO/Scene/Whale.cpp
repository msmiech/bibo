#include "Whale.hpp"

#include <algorithm>
#include <cmath>

#include "../Util/Math.hpp"

namespace bibo::scene {

using glm::vec2;
using glm::vec3;
using math::Approach;
using math::Flat;
using math::kLeft;
using math::kPi;
using math::kUp;
using math::Smooth;

namespace {
// It lies on two places under its body (along the model, how high the body is
// above them), a bit sunk into the sand; in the water its middle is this deep
// under the surface (all in units of the model)
const float kHeadRest = 0.45f, kTailRest = -0.4f;
const float kHeadHeight = 0.205f, kTailHeight = 0.12f, kDraft = 0.07f;
// Between the waves it moves this much slower
const float kTrough = 0.25f;
// How much faster it moves at the end of the way, when the water carries it
const float kLighter = 0.7f;
// It turns around while it drifts out, then it swims (seconds, m/s)
const float kTurnTime = 7.0f, kDriftSpeed = 1.5f, kSwimSpeed = 3.4f;
const float kDiveTime = 4.5f;  // the end of its farewell
const float kBlowTime = 0.9f;
const float kBlowPause = 8.0f, kSwimBlowPause = 4.2f;
const float kMarkerHeight = 0.5f;  // above its head (units of the model)
// Radius of the collision spheres along the body (units of the model)
struct Part {
  float along, radius;
};
const Part kParts[] = {{0.77f, 0.22f}, {0.45f, 0.235f}, {0.15f, 0.225f},
                       {-0.15f, 0.2f}, {-0.45f, 0.14f}, {-0.7f, 0.08f}};
}  // namespace

void Whale::Strand(vec2 nose, vec2 to_sea) {
  activity_ = Activity::kStranded;
  time_ = activity_time_ = 0.0f;
  to_sea_ = to_sea;
  middle_ = nose + to_sea * kScale;
  pushed_distance_ = speed_ = 0.0f;
  yaw_ = std::atan2(-to_sea.x, -to_sea.y);
  pitch_ = roll_ = tail_bend_ = 0.0f;
  blow_time_ = -1.0f;
  next_blow_ = 0.5f * kBlowPause;
  blew_ = false;
  Lie(1e3f);
}

void Whale::Leave() {
  activity_ = Activity::kAway;
  speed_ = 0.0f;
  blew_ = false;
}

void Whale::Lie(float time_delta) {
  const vec2 ahead(std::sin(yaw_), std::cos(yaw_));
  auto rest = [&](float along, float height) {
    const vec2 at = middle_ + ahead * (along * kScale);
    return std::max(ground_(at) + height * kScale,
                    water_(at) - kDraft * kScale);
  };
  const float head = rest(kHeadRest, kHeadHeight),
              tail = rest(kTailRest, kTailHeight);
  const float slope = std::atan2(head - tail, (kHeadRest - kTailRest) * kScale);
  const float height = tail - std::sin(slope) * kTailRest * kScale;
  pitch_ = Approach(pitch_, -slope, 0.4f, time_delta);
  center_ =
      vec3(middle_.x, Approach(center_.y, height, 0.4f, time_delta), middle_.y);
}

void Whale::Swim(float time_delta) {
  // Out backwards while it turns around, then ahead
  const float turned = Smooth(activity_time_ / kTurnTime);
  yaw_ = std::atan2(-to_sea_.x, -to_sea_.y) + kPi * turned;
  speed_ = glm::mix(kDriftSpeed, kSwimSpeed,
                    Smooth((activity_time_ - 0.7f * kTurnTime) / 4.0f));
  middle_ += to_sea_ * (speed_ * time_delta);
  const float dive =
      Smooth((activity_time_ - (kFarewellTime - kDiveTime)) / kDiveTime);
  if (dive <= 0.0f) {
    Lie(time_delta);
  } else {
    // Its head goes down first, the flukes come out of the water
    pitch_ = Approach(pitch_, 0.85f * Smooth(1.6f * dive), 0.2f, time_delta);
    center_ = vec3(middle_.x,
                   water_(middle_) - kScale * (kDraft + 1.5f * dive * dive),
                   middle_.y);
  }
}

void Whale::Update(float time_delta, bool pushed) {
  if (time_delta <= 0.0f || activity_ == Activity::kAway) {
    return;
  }
  time_ += time_delta;
  activity_time_ += time_delta;
  if (activity_ == Activity::kStranded) {
    // Every wave lifts it a bit
    const float wave = 0.5f - 0.5f * std::cos(2.0f * kPi * time_ / kWaveTime);
    const float speed = kPushSpeed * glm::mix(kTrough, 1.0f, wave) *
                        (1.0f + kLighter * GetProgress());
    speed_ = Approach(speed_, pushed ? speed : 0.0f, 0.25f, time_delta);
    const float step =
        std::min(speed_ * time_delta, kPushDistance - pushed_distance_);
    pushed_distance_ += step;
    middle_ += to_sea_ * step;
    Lie(time_delta);
    roll_ = (0.012f + 0.03f * GetProgress() + 0.05f * std::min(speed_, 1.0f)) *
            std::sin(2.0f * kPi * time_ / kWaveTime + 0.7f);
    // The tail beats a little, hopefully
    tail_bend_ = -0.12f + 0.07f * std::sin(0.9f * time_) +
                 0.18f * std::min(speed_, 1.0f) * std::sin(2.6f * time_);
    if (pushed_distance_ >= kPushDistance) {
      pushed_distance_ = kPushDistance;
      activity_ = Activity::kSwimming;
      activity_time_ = 0.0f;
      next_blow_ = 1.0f;
    }
  } else {
    Swim(time_delta);
    roll_ = Approach(roll_, 0.03f * std::sin(1.3f * time_), 0.3f, time_delta);
    tail_bend_ =
        0.22f * std::sin(1.9f * time_) + 0.35f * std::max(pitch_, 0.0f);
    if (activity_time_ >= kFarewellTime) {
      Leave();
      return;
    }
  }
  rotation_ = glm::angleAxis(yaw_, kUp) * glm::angleAxis(pitch_, kLeft) *
              glm::angleAxis(roll_, math::kForward);

  if (blow_time_ >= 0.0f) {
    blow_time_ += time_delta;
    blow_time_ = blow_time_ < kBlowTime ? blow_time_ : -1.0f;
  }
  next_blow_ -= time_delta;
  const bool diving = activity_ == Activity::kSwimming &&
                      activity_time_ > kFarewellTime - kDiveTime;
  if (next_blow_ <= 0.0f && !diving) {
    blow_time_ = 0.0f;
    blew_ = true;
    next_blow_ = activity_ == Activity::kStranded ? kBlowPause : kSwimBlowPause;
  }
}

float Whale::GetBlow() const {
  if (!IsVisible() || blow_time_ < 0.0f) {
    return 0.0f;
  }
  return activity_ == Activity::kStranded ? 0.3f : 1.0f;
}

bool Whale::IsAtNose(vec3 position, float reach) const {
  if (activity_ != Activity::kStranded) {
    return false;
  }
  const Sphere head = GetColliders().front();
  const vec2 from_head = Flat(position) - Flat(head.center);
  // In front of the head, not beside it
  return length(from_head) < head.radius + reach &&
         dot(from_head, -to_sea_) > 0.45f * length(from_head);
}

std::vector<Whale::Sphere> Whale::GetColliders() const {
  std::vector<Sphere> spheres;
  for (const Part& part : kParts) {
    // (the belly is flatter than the sides)
    spheres.push_back(
        {PointOf(vec3(0.0f, 0.0f, part.along)), part.radius * kScale});
  }
  return spheres;
}

vec3 Whale::GetMarkerPosition() const {
  return PointOf(vec3(0.0f, 0.0f, 0.75f)) +
         kUp * (kScale * kMarkerHeight + 0.12f * std::sin(time_ * 2.2f));
}

glm::quat Whale::GetMarkerRotation() const {
  return glm::angleAxis(time_ * 1.3f, kUp);
}

}  // namespace bibo::scene
