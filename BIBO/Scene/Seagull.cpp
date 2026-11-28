#include "Seagull.hpp"

#include <algorithm>
#include <glm/gtc/constants.hpp>

namespace bibo::scene {

namespace {
const float kPi = glm::pi<float>();
const glm::vec3 kUp(0.0f, 1.0f, 0.0f);
const glm::vec3 kLeft(1.0f, 0.0f, 0.0f);
const glm::vec3 kForward(0.0f, 0.0f, 1.0f);
// How fast it turns in the air (radians per second) and climbs or sinks
const float kTurnRate = 1.5f, kLandingTurnRate = 2.8f;
const float kMaxClimb = 3.5f, kMaxSink = 3.0f;
// It stays this far above the ground and the water while it flies
const float kClearance = 2.5f;
// The last stretch to its spot: straight down to it, slowly
const float kFinalDistance = 3.0f, kFinalSpeed = 2.2f;
// It walks this far from its spot
const float kWalkRadius = 2.5f;
// Beats of the wings per second
const float kFlapRate = 2.6f;

float WrapAngle(float angle) { return std::remainder(angle, 2.0f * kPi); }

float Approach(float value, float target, float half_life, float time_delta) {
  return value + (target - value) * (1.0f - std::exp2(-time_delta / half_life));
}

glm::vec2 Flat(glm::vec3 v) { return glm::vec2(v.x, v.z); }
}  // namespace

Seagull::Seagull(Ground ground, Surface surface)
    : ground_(std::move(ground)), surface_(std::move(surface)) {}

float Seagull::Uniform(float from, float to) {
  return from + (to - from) * static_cast<float>(random_() >> 8) *
                    (1.0f / 16777216.0f);
}

void Seagull::SetActivity(Activity next) {
  activity_ = next;
  activity_time_ = 0.0f;
}

void Seagull::Stand() {
  SetActivity(Activity::kStanding);
  position_ = spot_ + kUp * (kSeagullStandHeight * kScale);
  pitch_ = bank_ = speed_ = climb_ = 0.0f;
  next_change_ = Uniform(10.0f, 28.0f);
  next_walk_ = Uniform(2.0f, 6.0f);
}

void Seagull::TakeOff() {
  SetActivity(Activity::kTakingOff);
  speed_ = 2.5f;
  climb_ = 2.0f;
  next_change_ = Uniform(14.0f, 32.0f);
}

bool Seagull::Settle(glm::vec2 spot, std::uint32_t seed) {
  float height = 0.0f;
  if (!ground_(spot, height)) {
    return false;
  }
  random_.seed(seed);
  spot_ = glm::vec3(spot.x, height, spot.y);
  bear_ = glm::vec3(1e9f);
  time_ = Uniform(0.0f, 20.0f);
  flap_ = flap_phase_ = 0.0f;
  circle_radius_ = Uniform(8.0f, 14.0f);
  altitude_ = Uniform(kMinAltitude, kMaxAltitude);
  circle_direction_ = Uniform(0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f;
  yaw_ = Uniform(-kPi, kPi);
  if (seed % 3u == 0u) {
    // In the air already, on its circle
    float angle = Uniform(0.0f, 2.0f * kPi);
    glm::vec2 at =
        spot + circle_radius_ * glm::vec2(std::cos(angle), std::sin(angle));
    position_ =
        glm::vec3(at.x, std::max(surface_(at), height) + altitude_, at.y);
    yaw_ = std::atan2(-std::sin(angle) * circle_direction_,
                      std::cos(angle) * circle_direction_);
    SetActivity(Activity::kFlying);
    speed_ = kFlightSpeed;
    climb_ = pitch_ = bank_ = 0.0f;
    next_change_ = Uniform(8.0f, 30.0f);
  } else {
    Stand();
  }
  return true;
}

void Seagull::Leave() { Reset(); }

void Seagull::Reset() {
  SetActivity(Activity::kAway);
  bear_ = glm::vec3(1e9f);
}

void Seagull::Watch(glm::vec3 bear) { bear_ = bear; }

glm::vec3 Seagull::CirclePoint() const {
  glm::vec2 center = Flat(spot_);
  glm::vec2 offset = Flat(position_) - center;
  float angle = std::atan2(offset.y, offset.x) + 0.7f * circle_direction_;
  glm::vec2 at =
      center + circle_radius_ * glm::vec2(std::cos(angle), std::sin(angle));
  float height = std::max(surface_(at), spot_.y) + altitude_ +
                 0.8f * std::sin(time_ * 0.37f);
  return glm::vec3(at.x, height, at.y);
}

void Seagull::FlyTowards(glm::vec3 target, float speed, float turn_rate,
                         float time_delta) {
  glm::vec3 to_target = target - position_;
  float turn = WrapAngle(std::atan2(to_target.x, to_target.z) - yaw_);
  float step =
      std::clamp(turn, -turn_rate * time_delta, turn_rate * time_delta);
  yaw_ = WrapAngle(yaw_ + step);
  // It leans into the turn (+x is its left side)
  bank_ = Approach(bank_, std::clamp(-0.45f * step / time_delta, -0.7f, 0.7f),
                   0.25f, time_delta);
  speed_ = Approach(speed_, speed, 0.5f, time_delta);
  climb_ =
      Approach(climb_, std::clamp(1.2f * to_target.y, -kMaxSink, kMaxClimb),
               0.3f, time_delta);
  position_ += (GetDirection() * speed_ + kUp * climb_) * time_delta;
  pitch_ = Approach(pitch_, std::atan2(climb_, std::max(speed_, 1.0f)), 0.2f,
                    time_delta);
}

void Seagull::Update(float time_delta) {
  if (time_delta <= 0.0f || activity_ == Activity::kAway) {
    return;
  }
  time_ += time_delta;
  activity_time_ += time_delta;
  float bear_distance = glm::distance(Flat(bear_), Flat(position_));
  float bear_from_spot = glm::distance(Flat(bear_), Flat(spot_));
  float flapping = 0.0f;

  switch (activity_) {
    case Activity::kStanding:
    case Activity::kWalking: {
      if (bear_distance < kShyDistance) {
        // Away from the bear
        if (bear_distance > 1e-3f) {
          glm::vec2 away = Flat(position_) - Flat(bear_);
          yaw_ = std::atan2(away.x, away.y);
        }
        TakeOff();
        break;
      }
      if (activity_ == Activity::kWalking) {
        glm::vec2 here = Flat(position_);
        glm::vec2 to_target = walk_target_ - here;
        float distance = glm::length(to_target);
        float turn = WrapAngle(std::atan2(to_target.x, to_target.y) - yaw_);
        yaw_ = WrapAngle(
            yaw_ + std::clamp(turn, -3.0f * time_delta, 3.0f * time_delta));
        glm::vec2 next =
            here + Flat(GetDirection()) *
                       std::min(distance, kWalkSpeed * time_delta *
                                              std::max(0.0f, std::cos(turn)));
        float height;
        if (distance < 0.15f || !ground_(next, height)) {
          SetActivity(Activity::kStanding);
          pitch_ = 0.0f;
          break;
        }
        position_ =
            glm::vec3(next.x, height + kSeagullStandHeight * kScale, next.y);
        // The head bobs with every step
        pitch_ = 0.07f * std::sin(time_ * 11.0f);
        break;
      }
      next_change_ -= time_delta;
      next_walk_ -= time_delta;
      if (next_change_ <= 0.0f) {
        TakeOff();
      } else if (next_walk_ <= 0.0f) {
        next_walk_ = Uniform(3.0f, 8.0f);
        float angle = Uniform(0.0f, 2.0f * kPi);
        glm::vec2 candidate =
            Flat(spot_) + kWalkRadius * std::sqrt(Uniform(0.0f, 1.0f)) *
                              glm::vec2(std::cos(angle), std::sin(angle));
        float height;
        if (ground_(candidate, height) &&
            std::abs(height + kSeagullStandHeight * kScale - position_.y) <
                0.6f) {
          walk_target_ = candidate;
          SetActivity(Activity::kWalking);
        }
      }
      break;
    }
    case Activity::kTakingOff: {
      // Straight ahead and up first, then towards its circle
      glm::vec3 target = CirclePoint();
      FlyTowards(target, kFlightSpeed, activity_time_ < 0.7f ? 0.3f : kTurnRate,
                 time_delta);
      climb_ = std::max(climb_, 1.5f);
      flapping = 1.0f;
      if (position_.y > target.y - 1.5f || activity_time_ > 8.0f) {
        SetActivity(Activity::kFlying);
      }
      break;
    }
    case Activity::kFlying: {
      FlyTowards(CirclePoint(), kFlightSpeed, kTurnRate, time_delta);
      position_.y =
          std::max(position_.y, surface_(Flat(position_)) + kClearance);
      // Mostly gliding, a few beats every now and then and when it climbs
      flapping = climb_ > 0.8f || std::sin(time_ * 0.45f) > 0.6f ? 1.0f : 0.0f;
      if (activity_time_ > next_change_) {
        if (bear_from_spot > kLandDistance) {
          SetActivity(Activity::kLanding);
        } else {
          next_change_ += 3.0f;  // looks again soon
        }
      }
      break;
    }
    case Activity::kLanding: {
      if (bear_from_spot < kShyDistance) {
        SetActivity(Activity::kFlying);  // not next to the bear
        next_change_ = Uniform(6.0f, 14.0f);
        break;
      }
      glm::vec3 stand = spot_ + kUp * (kSeagullStandHeight * kScale);
      glm::vec3 to_stand = stand - position_;
      float distance = glm::length(to_stand);
      float flat_distance = glm::length(Flat(to_stand));
      if (distance < kFinalDistance) {
        // The last stretch: straight to its spot with beating wings
        if (distance < 0.05f) {
          Stand();
          break;
        }
        speed_ = Approach(speed_, kFinalSpeed, 0.2f, time_delta);
        position_ +=
            to_stand / distance * std::min(distance, speed_ * time_delta);
        if (flat_distance > 0.3f) {
          float turn = WrapAngle(std::atan2(to_stand.x, to_stand.z) - yaw_);
          yaw_ = WrapAngle(
              yaw_ + std::clamp(turn, -4.0f * time_delta, 4.0f * time_delta));
        }
        // It rears up to brake
        pitch_ = Approach(pitch_, 0.35f, 0.15f, time_delta);
        bank_ = Approach(bank_, 0.0f, 0.15f, time_delta);
        climb_ = 0.0f;
        flapping = 1.0f;
        break;
      }
      // Down a slope that ends at its spot, slower the closer it gets
      glm::vec3 target(
          stand.x,
          stand.y + std::clamp(0.45f * (flat_distance - 1.5f), 0.0f, altitude_),
          stand.z);
      float speed =
          glm::mix(kFinalSpeed + 1.0f, kFlightSpeed,
                   std::clamp((flat_distance - 2.0f) / 10.0f, 0.0f, 1.0f));
      FlyTowards(target, speed, kLandingTurnRate, time_delta);
      // Not lower than where it will stand
      position_.y = std::max({position_.y, stand.y,
                              surface_(Flat(position_)) +
                                  std::min(kClearance, 0.3f * flat_distance)});
      flapping = flat_distance < 8.0f ? 1.0f : 0.0f;
      break;
    }
    case Activity::kAway:
      break;
  }
  flap_ = Approach(flap_, flapping, 0.3f, time_delta);
  flap_phase_ +=
      time_delta * 2.0f * kPi *
      (kFlapRate + (activity_ == Activity::kTakingOff ? 0.9f : 0.0f));
  flap_phase_ = std::fmod(flap_phase_, 2.0f * kPi);
}

std::vector<Seagull::Part> Seagull::GetParts() const {
  std::vector<Part> parts;
  if (activity_ == Activity::kAway) {
    return parts;
  }
  glm::quat body = glm::angleAxis(yaw_, kUp) * glm::angleAxis(-pitch_, kLeft) *
                   glm::angleAxis(bank_, kForward);
  parts.push_back({CreatureModel::kSeagullBody, position_, body, kScale});
  if (!IsAirborne()) {
    parts.push_back({CreatureModel::kSeagullLegs, position_, body, kScale});
    parts.push_back(
        {CreatureModel::kSeagullFoldedWings, position_, body, kScale});
    return parts;
  }
  // Gliding: the wings a bit up, their tips hang down. Beating: the tips
  // follow the inner wings
  float inner = glm::mix(0.16f, 0.1f + 0.6f * std::sin(flap_phase_), flap_);
  float outer =
      glm::mix(-0.24f, -0.1f + 0.5f * std::sin(flap_phase_ - 1.0f), flap_);
  for (float sign : {1.0f, -1.0f}) {
    bool left = sign > 0.0f;
    glm::vec3 mirror(sign, 1.0f, 1.0f);
    glm::quat inner_rotation = body * glm::angleAxis(sign * inner, kForward);
    glm::vec3 shoulder =
        position_ + body * (kSeagullShoulder * mirror * kScale);
    parts.push_back({left ? CreatureModel::kSeagullWingInnerLeft
                          : CreatureModel::kSeagullWingInnerRight,
                     shoulder, inner_rotation, kScale});
    parts.push_back(
        {left ? CreatureModel::kSeagullWingOuterLeft
              : CreatureModel::kSeagullWingOuterRight,
         shoulder + inner_rotation * (kSeagullWrist * mirror * kScale),
         inner_rotation * glm::angleAxis(sign * outer, kForward), kScale});
  }
  return parts;
}

}  // namespace bibo::scene
