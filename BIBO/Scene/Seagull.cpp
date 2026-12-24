#include "Seagull.hpp"

#include <algorithm>

#include "../Util/Math.hpp"
#include "../World/Noise.hpp"
#include "IdleMotion.hpp"

namespace bibo::scene {

using math::Approach;
using math::Flat;
using math::kForward;
using math::kLeft;
using math::kPi;
using math::kUp;
using math::Uniform;
using math::WrapAngle;

namespace {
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
// A bear that runs frightens it from further away (part of kShyDistance)
const float kHasteReach = 0.35f;
// Its legs swing this far (radians), which makes a step cycle this long
const float kLegSwing = 0.48f;
const float kStrideLength =
    4.0f * kLegSwing * (kSeagullStandHeight + kSeagullHip.y) * Seagull::kScale;

float DurationOf(Seagull::Act act, std::mt19937& random) {
  switch (act) {
    case Seagull::Act::kPeck:
      return Uniform(random, 1.2f, 2.4f);
    case Seagull::Act::kPreen:
      return Uniform(random, 2.2f, 4.0f);
    case Seagull::Act::kCall:
      return 2.2f;
    case Seagull::Act::kLook:
      break;
  }
  return Uniform(random, 1.5f, 4.0f);
}

/**
 * A leg in its step: the angle at the hip (forward), how far it is lifted
 */
glm::vec2 Step(float phase) {
  phase -= std::floor(phase);
  if (phase < 0.5f) {
    return glm::vec2(kLegSwing * (1.0f - 4.0f * phase), 0.0f);
  }
  float t = 2.0f * phase - 1.0f;
  return glm::vec2(kLegSwing * (2.0f * math::Smooth(t) - 1.0f),
                   std::sin(kPi * t));
}
}  // namespace

Seagull::Seagull(Ground ground, Surface surface)
    : ground_(std::move(ground)), surface_(std::move(surface)) {}

void Seagull::SetActivity(Activity next) {
  activity_ = next;
  activity_time_ = 0.0f;
}

void Seagull::Stand() {
  SetActivity(Activity::kStanding);
  position_ = spot_ + kUp * (kSeagullStandHeight * kScale);
  pitch_ = bank_ = speed_ = climb_ = 0.0f;
  next_change_ = Uniform(random_, 10.0f, 28.0f);
  next_walk_ = Uniform(random_, 2.0f, 6.0f);
  act_ = Act::kLook;
  act_time_ = 0.0f;
  act_duration_ = Uniform(random_, 1.0f, 2.5f);
  alarm_time_ = -1.0f;
}

void Seagull::TakeOff() {
  SetActivity(Activity::kTakingOff);
  speed_ = 2.5f;
  climb_ = 2.0f;
  next_change_ = Uniform(random_, 14.0f, 32.0f);
}

void Seagull::FleeFrom(glm::vec2 threat) {
  glm::vec2 away = Flat(position_) - threat;
  if (glm::length(away) > 1e-3f) {
    yaw_ = std::atan2(away.x, away.y);
  }
  TakeOff();
}

void Seagull::Alarm(glm::vec3 from) {
  if (!IsAirborne() && alarm_time_ < 0.0f) {
    alarm_from_ = from;
    alarm_time_ = Uniform(random_, 0.1f, 0.7f);
  }
}

bool Seagull::Settle(glm::vec2 spot, std::uint32_t seed) {
  float height = 0.0f;
  if (!ground_(spot, height)) {
    return false;
  }
  random_.seed(seed);
  seed_ = seed;
  last_bear_ = glm::vec3(1e9f);
  haste_ = alert_ = head_yaw_ = head_pitch_ = stoop_ = beak_ = 0.0f;
  step_phase_ = stride_ = tucked_ = 0.0f;
  alarm_time_ = -1.0f;
  alarmed_ = false;
  spot_ = glm::vec3(spot.x, height, spot.y);
  bear_ = glm::vec3(1e9f);
  time_ = Uniform(random_, 0.0f, 20.0f);
  flap_ = flap_phase_ = 0.0f;
  circle_radius_ = Uniform(random_, 8.0f, 14.0f);
  altitude_ = Uniform(random_, kMinAltitude, kMaxAltitude);
  circle_direction_ = Uniform(random_, 0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f;
  yaw_ = Uniform(random_, -kPi, kPi);
  if (seed % 3u == 0u) {
    // In the air already, on its circle
    float angle = Uniform(random_, 0.0f, 2.0f * kPi);
    glm::vec2 at =
        spot + circle_radius_ * glm::vec2(std::cos(angle), std::sin(angle));
    position_ =
        glm::vec3(at.x, std::max(surface_(at), height) + altitude_, at.y);
    yaw_ = std::atan2(-std::sin(angle) * circle_direction_,
                      std::cos(angle) * circle_direction_);
    SetActivity(Activity::kFlying);
    speed_ = kFlightSpeed;
    climb_ = pitch_ = bank_ = 0.0f;
    tucked_ = 1.0f;
    next_change_ = Uniform(random_, 8.0f, 30.0f);
  } else {
    Stand();
  }
  return true;
}

void Seagull::Leave() { Reset(); }

void Seagull::Reset() {
  SetActivity(Activity::kAway);
  bear_ = glm::vec3(1e9f);
  alarmed_ = false;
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

void Seagull::WalkOn(float time_delta) {
  glm::vec2 here = Flat(position_);
  glm::vec2 to_target = walk_target_ - here;
  float distance = glm::length(to_target);
  float turn = WrapAngle(std::atan2(to_target.x, to_target.y) - yaw_);
  yaw_ =
      WrapAngle(yaw_ + std::clamp(turn, -3.0f * time_delta, 3.0f * time_delta));
  float length = std::min(
      distance, kWalkSpeed * time_delta * std::max(0.0f, std::cos(turn)));
  glm::vec2 next = here + Flat(GetDirection()) * length;
  float height;
  if (distance < 0.15f || !ground_(next, height)) {
    SetActivity(Activity::kStanding);
    return;
  }
  position_ = glm::vec3(next.x, height + kSeagullStandHeight * kScale, next.y);
  step_phase_ += length / kStrideLength;
  step_phase_ -= std::floor(step_phase_);
}

void Seagull::Behave(float time_delta) {
  const glm::vec3 to_bear = bear_ - position_;
  const float distance = glm::length(Flat(to_bear));
  const bool alert = !IsAirborne() && distance < kAlertDistance;
  alert_ = Approach(alert_, alert ? 1.0f : 0.0f, 0.12f, time_delta);

  // One thing after the other while it stands; while it sees the bear it only
  // looks at it
  act_time_ += time_delta;
  if (activity_ != Activity::kStanding || alert) {
    act_ = Act::kLook;
    act_time_ = 0.0f;
  } else if (act_time_ > act_duration_) {
    float choice = Uniform(random_, 0.0f, 1.0f);
    act_ = act_ != Act::kLook ? Act::kLook
           : choice < 0.45f   ? Act::kPeck
           : choice < 0.75f   ? Act::kPreen
                              : Act::kCall;
    act_time_ = 0.0f;
    act_duration_ = DurationOf(act_, random_);
  }

  float yaw = 0.0f, pitch = 0.0f, stoop = 0.0f, beak = 0.0f;
  switch (act_) {
    case Act::kLook: {
      // Quick turns of the head with pauses, like birds do (it sees best to
      // its sides)
      std::uint32_t look = world::noise::Hash(
          static_cast<int>(std::floor(time_ / 1.1f)), 1, seed_);
      yaw = (static_cast<float>(look % 1000u) / 1000.0f - 0.5f) * 1.9f;
      pitch =
          (static_cast<float>(look / 1000u % 1000u) / 1000.0f - 0.5f) * 0.4f;
      break;
    }
    case Act::kPeck:
      // Down, a few quick pecks, and up to swallow
      stoop = act_time_ < act_duration_ - 0.4f ? 1.0f : 0.0f;
      pitch =
          stoop > 0.0f ? -0.15f + 0.22f * std::sin(act_time_ * 17.0f) : 0.45f;
      beak = 0.3f * std::max(0.0f, std::sin(act_time_ * 17.0f + 0.8f));
      break;
    case Act::kPreen:
      // The beak goes through the feathers of a wing
      yaw = (seed_ % 2u == 0u ? 1.0f : -1.0f) *
            (2.35f + 0.12f * std::sin(act_time_ * 5.0f));
      pitch = -0.45f + 0.12f * std::sin(act_time_ * 13.0f);
      beak = 0.15f * std::max(0.0f, std::sin(act_time_ * 13.0f));
      break;
    case Act::kCall: {
      // The head goes down first, then far back with an open beak
      pitch = act_time_ < 0.4f ? -0.7f : 0.75f;
      beak = act_time_ > 0.45f && act_time_ < act_duration_ - 0.25f
                 ? 0.55f + 0.45f * std::sin(act_time_ * 21.0f)
                 : 0.0f;
      break;
    }
  }
  if (alert) {
    // One eye on the bear
    float look = WrapAngle(std::atan2(to_bear.x, to_bear.z) - yaw_);
    yaw = std::clamp(look, -2.2f, 2.2f);
    pitch = 0.1f;
    beak = 0.0f;
  } else if (IsAirborne()) {
    // Down to the ground, and it calls now and then
    const bool landing = activity_ == Activity::kLanding;
    yaw = landing ? 0.0f : 0.5f * idle::Wander(0.9f * time_, seed_);
    pitch = landing ? -0.35f : -0.2f - 0.7f * pitch_;
    beak = idle::Pulse(time_, 7.0f, 0.9f, seed_) *
           (0.6f + 0.4f * std::sin(time_ * 19.0f));
  } else if (activity_ == Activity::kWalking) {
    // The head stays behind and catches up with every step
    yaw = 0.0f;
    pitch = -0.05f + 0.07f * std::sin(4.0f * kPi * step_phase_);
  }
  head_yaw_ = Approach(head_yaw_, yaw, 0.055f, time_delta);
  head_pitch_ = Approach(head_pitch_, pitch, 0.05f, time_delta);
  stoop_ = Approach(stoop_, stoop, 0.09f, time_delta);
  beak_ = Approach(beak_, beak, 0.02f, time_delta);
  stride_ = Approach(stride_, activity_ == Activity::kWalking ? 1.0f : 0.0f,
                     0.07f, time_delta);
  // The legs trail behind it in the air, it stretches them out to land
  const bool legs_down =
      !IsAirborne() || (activity_ == Activity::kLanding &&
                        distance_to_spot_ < 2.0f * kFinalDistance);
  tucked_ = Approach(tucked_, legs_down ? 0.0f : 1.0f, 0.18f, time_delta);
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
  float bear_speed = glm::distance(Flat(bear_), Flat(last_bear_)) / time_delta;
  last_bear_ = bear_;
  // (faster than that: the bear was put somewhere else)
  haste_ = Approach(
      haste_,
      bear_speed < 30.0f ? glm::smoothstep(4.0f, 10.0f, bear_speed) : 0.0f,
      0.15f, time_delta);
  distance_to_spot_ = glm::distance(position_, spot_);

  switch (activity_) {
    case Activity::kStanding:
    case Activity::kWalking: {
      if (bear_distance < kShyDistance * (1.0f + kHasteReach * haste_)) {
        alarmed_ = true;
        FleeFrom(Flat(bear_));
        break;
      }
      if (alarm_time_ >= 0.0f && (alarm_time_ -= time_delta) <= 0.0f) {
        FleeFrom(Flat(alarm_from_));
        break;
      }
      if (activity_ == Activity::kWalking) {
        WalkOn(time_delta);
        break;
      }
      next_change_ -= time_delta;
      next_walk_ -= time_delta;
      if (next_change_ <= 0.0f) {
        TakeOff();
      } else if (next_walk_ <= 0.0f && act_ == Act::kLook) {
        next_walk_ = Uniform(random_, 3.0f, 8.0f);
        float angle = Uniform(random_, 0.0f, 2.0f * kPi);
        glm::vec2 candidate =
            Flat(spot_) + kWalkRadius *
                              std::sqrt(Uniform(random_, 0.0f, 1.0f)) *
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
        next_change_ = Uniform(random_, 6.0f, 14.0f);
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
  Behave(time_delta);
}

std::vector<Seagull::Part> Seagull::GetParts() const {
  std::vector<Part> parts;
  if (activity_ == Activity::kAway) {
    return parts;
  }
  const bool airborne = IsAirborne();
  const glm::quat turn = glm::angleAxis(yaw_, kUp);
  // On the ground the body leans over its legs: down when it pecks, up when it
  // stretches its neck or calls; it rocks with every step
  const float calling = act_ == Act::kCall && !airborne
                            ? math::Envelope(act_time_, act_duration_, 0.3f)
                            : 0.0f;
  const float step = 2.0f * kPi * step_phase_;
  float pitch = pitch_, bank = bank_;
  if (!airborne) {
    pitch = -0.62f * stoop_ + 0.13f * alert_ + 0.14f * calling;
    bank = 0.07f * stride_ * std::sin(step);
  }
  const glm::quat body =
      turn * glm::angleAxis(-pitch, kLeft) * glm::angleAxis(bank, kForward);
  // Every beat of the wings lifts it a bit; it breathes
  glm::vec3 center = position_;
  center.y +=
      kScale * (airborne ? -0.022f * flap_ * std::sin(flap_phase_ - 0.4f)
                         : 0.0015f * std::sin(time_ * 2.6f) - 0.012f * stoop_ +
                               0.004f * stride_ * std::cos(2.0f * step));
  auto on_body = [&](glm::vec3 point) {
    return center + body * (point * kScale);
  };
  parts.push_back({CreatureModel::kSeagullBody, center, body, kScale});

  // The head on its neck: stretched forward and up when it is alert
  const glm::quat head = body * glm::angleAxis(head_yaw_, kUp) *
                         glm::angleAxis(-(head_pitch_ - 0.45f * stoop_ -
                                          (airborne ? 0.0f : 0.8f * pitch)),
                                        kLeft);
  const glm::vec3 neck = on_body(
      kSeagullNeck + glm::vec3(0.0f, 0.03f, 0.006f) * alert_ +
      glm::vec3(0.0f, -0.004f, 0.02f) * stoop_ +
      glm::vec3(0.0f, 0.0f, 0.012f) * (stride_ * std::sin(2.0f * step)));
  parts.push_back({CreatureModel::kSeagullHead, neck, head, kScale});
  parts.push_back({CreatureModel::kSeagullBeak,
                   neck + head * (kSeagullHinge * kScale),
                   head * glm::angleAxis(0.45f * beak_, kLeft), kScale});

  // The legs: upright under the body, along the tail in the air
  for (int side = 0; side < 2; ++side) {
    const glm::vec3 mirror(side == 0 ? 1.0f : -1.0f, 1.0f, 1.0f);
    const glm::vec2 swing =
        Step(step_phase_ + (side == 0 ? 0.0f : 0.5f)) * stride_;
    const glm::vec3 hip = on_body(kSeagullHip * mirror);
    if (airborne) {
      // (stretched forward just before it touches the ground)
      parts.push_back(
          {CreatureModel::kSeagullLeg, hip,
           body * glm::angleAxis(1.45f * tucked_ - 0.45f * (1.0f - tucked_),
                                 kLeft),
           kScale * (1.0f - 0.25f * tucked_)});
      continue;
    }
    // It reaches the ground (a foot in the air is drawn up a bit)
    float length = (hip.y - (position_.y - kSeagullStandHeight * kScale)) /
                   ((kSeagullStandHeight + kSeagullHip.y) * std::cos(swing.x));
    parts.push_back({CreatureModel::kSeagullLeg, hip,
                     turn * glm::angleAxis(-swing.x, kLeft),
                     length * (1.0f - 0.2f * swing.y)});
  }

  if (!airborne) {
    parts.push_back({CreatureModel::kSeagullFoldedWings, center, body, kScale});
    return parts;
  }
  // Gliding: the wings a bit up, their tips hang down. Beating: quickly up, the
  // tips follow the inner wings; the front edge goes down with the beat, the
  // tips are drawn back on the way up.
  const float beat = std::sin(flap_phase_ + 0.3f * std::sin(flap_phase_));
  const float stroke = std::cos(flap_phase_);  // > 0: on the way up
  const float drift = 0.03f * std::sin(time_ * 1.9f);
  float inner = glm::mix(0.16f + drift, 0.1f + 0.62f * beat, flap_);
  float outer = glm::mix(-0.24f - drift,
                         -0.12f + 0.55f * std::sin(flap_phase_ - 1.0f), flap_);
  float twist = 0.16f * flap_ * stroke;
  float fold = 0.1f + 0.35f * flap_ * std::max(0.0f, stroke);
  for (float sign : {1.0f, -1.0f}) {
    bool left = sign > 0.0f;
    glm::vec3 mirror(sign, 1.0f, 1.0f);
    glm::quat inner_rotation = body * glm::angleAxis(sign * inner, kForward) *
                               glm::angleAxis(-twist, kLeft);
    glm::vec3 shoulder = on_body(kSeagullShoulder * mirror);
    parts.push_back({left ? CreatureModel::kSeagullWingInnerLeft
                          : CreatureModel::kSeagullWingInnerRight,
                     shoulder, inner_rotation, kScale});
    parts.push_back(
        {left ? CreatureModel::kSeagullWingOuterLeft
              : CreatureModel::kSeagullWingOuterRight,
         shoulder + inner_rotation * (kSeagullWrist * mirror * kScale),
         inner_rotation * glm::angleAxis(sign * outer, kForward) *
             glm::angleAxis(sign * fold, kUp) *
             glm::angleAxis(-0.6f * twist, kLeft),
         kScale});
  }
  return parts;
}

}  // namespace bibo::scene
