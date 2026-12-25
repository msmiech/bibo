#include "Hedgehog.hpp"

#include <algorithm>
#include <cmath>
#include <glm/gtc/quaternion.hpp>

#include "../Util/Math.hpp"
#include "../World/WorldGenerator.hpp"
#include "HedgehogModel.hpp"
#include "IdleMotion.hpp"

namespace bibo::scene {

using math::Approach;
using math::Flat;
using math::kPi;
using math::kUp;
using math::Uniform;
using math::WrapAngle;

namespace {
const float kTurnRate = 1.6f;  // radians per second
const float kHopDuration = 0.45f;
const float kHopHeight = 0.5f;
// It stays curled up at least this long, and until the bear is this far away
const float kCurlTime = 2.5f, kCurlSafe = 5.0f;
// It looks at the bear within this distance
const float kLookDistance = 9.0f;
// How much earlier it runs away from a bear that runs (part of kShyDistance)
const float kHasteReach = 0.5f;
// It stops at least this far from the edge of the trail
const float kTrailDistance = 0.6f;
// Its height follows the ground smoothly, up to this far above or in it
const float kSink = 0.2f;

// It trots with short, quick steps: diagonal pairs of feet step together
const Footwork::Gait kTrot = {.offsets = {0.0f, 0.5f, 0.54f, 0.04f},
                              .duty = 0.56f,
                              .stride = 0.27f * Hedgehog::kScale,
                              .lift = 0.045f * Hedgehog::kScale};

std::array<glm::vec3, 4> Feet() {
  std::array<glm::vec3, 4> feet;
  for (int i = 0; i < 4; ++i) {
    feet[i] = HedgehogModel::Joints()[HedgehogModel::kFootFrontLeft + i] *
              Hedgehog::kScale;
  }
  return feet;
}
}  // namespace

Hedgehog::Ground Hedgehog::TrackFloor(const world::WorldGenerator& generator) {
  const world::WorldGenerator* world = &generator;
  return [world](glm::vec2 point, float& height) {
    height = world->Height(point);
    world::TrackPath::Nearest nearest = world->GetPath().FindNearest(point);
    return nearest.found &&
           std::abs(nearest.lateral) < nearest.floor_half_width - 1.0f &&
           height > world->GetSeaLevel() + 0.3f &&
           std::abs(height - nearest.floor_height) < 1.5f;
  };
}

Hedgehog::RestingPlace Hedgehog::BesideTrail(
    const world::WorldGenerator& generator) {
  const world::WorldGenerator* world = &generator;
  return [world](glm::vec2 point) {
    const world::TrackPath::Nearest nearest =
        world->GetPath().FindNearest(point);
    return std::abs(nearest.trail_lateral) >
           world::TrackPath::kTrailHalfWidth + kTrailDistance;
  };
}

Hedgehog::Hedgehog(glm::vec2 home, glm::vec2 start_direction,
                   std::uint32_t seed, Ground ground, RestingPlace rests_at)
    : home_(home),
      start_heading_(glm::length(start_direction) > 1e-6f
                         ? glm::normalize(start_direction)
                         : glm::vec2(0.0f, 1.0f)),
      ground_(std::move(ground)),
      rests_at_(std::move(rests_at)),
      seed_(seed),
      feet_(Feet()) {
  Reset();
}

void Hedgehog::Reset() {
  random_.seed(seed_);
  float height = 0.0f;
  ground_(home_, height);
  position_ = glm::vec3(home_.x, height, home_.y);
  yaw_ = std::atan2(start_heading_.x, start_heading_.y);
  target_ = rested_at_ = home_;
  walking_ = scurrying_ = false;
  bear_ = last_bear_ = glm::vec3(1e9f);
  wait_time_ = Uniform(random_, 0.5f, 3.0f);
  rests_ = 0;
  stride_ = time_ = speed_ = turn_ = haste_ = 0.0f;
  curl_ = peek_ = head_yaw_ = head_pitch_ = alert_ = 0.0f;
  hop_time_ = curl_time_ = -1.0f;
  feet_.Place({position_, glm::angleAxis(yaw_, kUp)},
              [](glm::vec3 foot) { return foot; });
}

void Hedgehog::Startle() {
  if (hop_time_ < 0.0f) {
    hop_time_ = 0.0f;
    CurlUp();
  }
}

void Hedgehog::Watch(glm::vec3 bear) { bear_ = bear; }

void Hedgehog::CurlUp() {
  Stop(Uniform(random_, 0.8f, 2.0f));
  curl_time_ = 0.0f;
}

void Hedgehog::Stop(float wait) {
  walking_ = scurrying_ = false;
  rested_at_ = Flat(position_);
  wait_time_ = wait;
  speed_ = 0.0f;
  ++rests_;
}

bool Hedgehog::Scurry(glm::vec2 from_bear) {
  // Not too far from home, a bit to the side if straight away is not possible
  const glm::vec2 here = Flat(position_);
  const glm::vec2 straight = glm::normalize(from_bear);
  for (float turn : {0.0f, 0.6f, -0.6f, 1.2f, -1.2f}) {
    glm::vec2 away(straight.x * std::cos(turn) - straight.y * std::sin(turn),
                   straight.x * std::sin(turn) + straight.y * std::cos(turn));
    glm::vec2 candidate = here + away * 2.5f;
    float height;
    if (glm::distance(candidate, home_) < 1.5f * kHomeRadius &&
        ground_(candidate, height) && CanRestAt(candidate)) {
      target_ = candidate;
      walking_ = scurrying_ = true;
      return true;
    }
  }
  return false;
}

void Hedgehog::ChooseTarget() {
  // A spot near its home where it can walk, not right where it is
  for (int attempt = 0; attempt < 12; ++attempt) {
    float angle = Uniform(random_, 0.0f, 2.0f * kPi);
    float distance = kHomeRadius * std::sqrt(Uniform(random_, 0.0f, 1.0f));
    glm::vec2 candidate =
        home_ + distance * glm::vec2(std::cos(angle), std::sin(angle));
    glm::vec2 here(position_.x, position_.z);
    float height;
    if (glm::distance(candidate, here) > 1.5f && ground_(candidate, height) &&
        CanRestAt(candidate) && ground_(0.5f * (candidate + here), height)) {
      target_ = candidate;
      walking_ = true;
      return;
    }
  }
  wait_time_ = 1.0f;
}

void Hedgehog::React(float time_delta) {
  const glm::vec2 from_bear = Flat(position_) - Flat(bear_);
  const float distance = glm::length(from_bear);
  const float speed = glm::distance(Flat(bear_), Flat(last_bear_)) / time_delta;
  last_bear_ = bear_;
  // (faster than that: the bear was put somewhere else)
  float haste = speed < 30.0f ? glm::smoothstep(4.0f, 10.0f, speed) : 0.0f;
  haste_ = Approach(haste_, haste, 0.15f, time_delta);

  if (IsCurledUp()) {
    curl_time_ += time_delta;
    if (distance < kCurlDistance) {
      // Not yet
      curl_time_ = std::min(curl_time_, 0.5f * kCurlTime);
    } else if (curl_time_ > kCurlTime && distance > kCurlSafe) {
      curl_time_ = -1.0f;
    } else if (curl_time_ > 3.0f * kCurlTime) {
      // The bear just stands there: it tries to sneak away
      curl_time_ = -1.0f;
      if (!Scurry(from_bear)) {
        CurlUp();
      }
    }
    return;
  }
  if (hop_time_ >= 0.0f || distance < 1e-3f) {
    return;
  }
  if (distance < kCurlDistance) {
    CurlUp();
  } else if (!scurrying_ &&
             distance < kShyDistance * (1.0f + kHasteReach * haste_) &&
             !Scurry(from_bear) && distance < kShyDistance) {
    CurlUp();  // cornered
  }
}

void Hedgehog::Walk(float time_delta) {
  const glm::vec2 here = Flat(position_);
  const glm::vec2 to_target = target_ - here;
  if (glm::length(to_target) < 0.3f && CanRestAt(here)) {
    Stop(Uniform(random_, 1.5f, 4.5f));  // sniffs around
    return;
  }
  // Turns towards the target, walks slower while it is not looking there
  const float turn_rate = kTurnRate * (scurrying_ ? 2.2f : 1.0f) * time_delta;
  float difference = WrapAngle(std::atan2(to_target.x, to_target.y) - yaw_);
  yaw_ = WrapAngle(yaw_ + std::clamp(difference, -turn_rate, turn_rate));
  speed_ = Approach(speed_, kWalkSpeed * (scurrying_ ? kScurryFactor : 1.0f),
                    0.08f, time_delta);
  float speed = speed_ * std::clamp(std::cos(difference), 0.0f, 1.0f);
  glm::vec2 next =
      here + glm::vec2(std::sin(yaw_), std::cos(yaw_)) * (speed * time_delta);
  float height;
  if (ground_(next, height)) {
    // Smoothly over the bumps, but never far above or in the ground
    const float smoothed = position_.y + (height - position_.y) *
                                             std::min(1.0f, time_delta * 10.0f);
    position_ = glm::vec3(
        next.x, std::clamp(smoothed, height - kSink, height + kSink), next.y);
  } else if (!CanRestAt(here)) {
    target_ = rested_at_;  // not on the trail: back to where it came from
  } else {
    // e.g. the edge of the water: it looks for another way
    Stop(Uniform(random_, 0.5f, 1.5f));
  }
}

void Hedgehog::Update(float time_delta) {
  if (time_delta <= 0.0f) {
    return;
  }
  time_ += time_delta;
  if (hop_time_ >= 0.0f) {
    hop_time_ += time_delta;
    if (hop_time_ > kHopDuration) {
      hop_time_ = -1.0f;
    }
  }
  const glm::vec3 last_position = position_;
  const float last_yaw = yaw_;
  React(time_delta);
  if (walking_) {
    Walk(time_delta);
  } else if (!IsCurledUp()) {
    wait_time_ -= time_delta;
    if (wait_time_ <= 0.0f) {
      ChooseTarget();
    }
  }
  stride_ = Approach(stride_, walking_ ? 1.0f : 0.0f, 0.1f, time_delta);
  turn_ = Approach(turn_, WrapAngle(yaw_ - last_yaw) / time_delta, 0.08f,
                   time_delta);

  // The ball: closed quickly, opened slowly; before that it peeks out
  curl_ = Approach(curl_, IsCurledUp() ? 1.0f : 0.0f,
                   IsCurledUp() ? 0.07f : 0.22f, time_delta);
  const bool peeking =
      curl_time_ > 0.6f * kCurlTime &&
      glm::distance(Flat(bear_), Flat(position_)) > kCurlDistance;
  peek_ = Approach(peek_, peeking ? 1.0f : 0.0f, 0.2f, time_delta);

  // The head looks at the bear
  const glm::vec3 to_bear = bear_ - position_;
  const float distance = glm::length(Flat(to_bear));
  const bool looking = distance < kLookDistance && !scurrying_;
  float look = WrapAngle(std::atan2(to_bear.x, to_bear.z) - yaw_);
  // (not at one behind it)
  bool sees = looking && std::abs(look) < 2.0f;
  head_yaw_ = Approach(head_yaw_, sees ? std::clamp(look, -0.7f, 0.7f) : 0.0f,
                       0.15f, time_delta);
  head_pitch_ = Approach(
      head_pitch_,
      sees ? std::clamp(std::atan2(to_bear.y - 0.5f, std::max(distance, 0.5f)),
                        -0.2f, 0.45f)
           : 0.0f,
      0.15f, time_delta);
  alert_ = Approach(alert_, sees ? 1.0f : 0.0f, 0.15f, time_delta);

  auto onto_ground = [this](glm::vec3 foot) {
    float height = position_.y;
    ground_(Flat(foot), height);
    foot.y = std::clamp(height, position_.y - 0.3f, position_.y + 0.3f);
    return foot;
  };
  feet_.Update(time_delta, {position_, glm::angleAxis(yaw_, kUp)},
               (position_ - last_position) / time_delta, kTrot, onto_ground);
}

float Hedgehog::GetHop() const {
  if (hop_time_ < 0.0f) {
    return 0.0f;
  }
  float t = hop_time_ / kHopDuration;
  return 4.0f * kHopHeight * t * (1.0f - t);
}

float Hedgehog::GetColliderRadius() const {
  return kHedgehogBodyRadius * kScale * 0.95f;
}

glm::vec3 Hedgehog::GetColliderCenter() const {
  // Resting on the ground (the body is flatter than the sphere)
  return position_ +
         kUp * (GetHop() + std::max(kHedgehogBodyHeight * kScale,
                                    GetColliderRadius() + 0.02f * kScale));
}

Hedgehog::Pose Hedgehog::GetPose() const {
  using Model = HedgehogModel;
  const auto& joints = Model::Joints();
  const float cycle = math::kTau * feet_.GetPhase();
  const float hop = GetHop();
  const float still = (1.0f - stride_) * (1.0f - curl_);
  // While it stands it sniffs at the ground, at every third rest in the wind
  // (in bursts), and shakes itself now and then
  const bool in_the_wind = rests_ % 3 == 2;
  const float relaxed = still * (1.0f - alert_);
  const float burst = std::max(0.0f, std::sin(time_ * 1.3f));
  const float sniff = std::sin(time_ * 17.0f) * burst;
  const float shiver = idle::Pulse(time_, 9.0f, 0.7f, seed_) * relaxed;
  const float shake = shiver * std::sin(time_ * 38.0f);
  const float breath = std::sin(time_ * (3.0f + 4.0f * curl_));

  Pose pose;
  // Bobs with every step and waddles from side to side; it leans on the slope
  // under its feet
  glm::vec3 ahead = feet_.GetGround(0) + feet_.GetGround(1) -
                    feet_.GetGround(2) - feet_.GetGround(3);
  float slope =
      std::clamp(std::atan2(ahead.y, std::max(glm::length(Flat(ahead)), 1e-3f)),
                 -0.5f, 0.5f);
  float hop_pitch = hop_time_ >= 0.0f
                        ? 0.18f * std::sin(kPi * hop_time_ / kHopDuration)
                        : 0.0f;
  float bob = stride_ * 0.012f * std::abs(std::sin(cycle));
  float roll = stride_ * 0.07f * std::sin(cycle) + 0.09f * shake;
  float sway = stride_ * 0.06f * std::cos(cycle);
  // Curled up its face and its feet are tucked in underneath: the front rolls
  // down to the ground (it opens a bit when it peeks out)
  const float ball = math::Smooth(curl_) * (1.0f - 0.35f * peek_);
  const glm::mat3 turn = glm::mat3_cast(glm::angleAxis(yaw_, kUp));
  const glm::mat3 body_turn =
      turn * glm::mat3_cast(glm::angleAxis(-(slope + hop_pitch), math::kLeft) *
                            glm::angleAxis(sway, kUp) *
                            glm::angleAxis(roll, math::kForward) *
                            glm::angleAxis(1.3f * ball, math::kLeft));
  // Around the middle of the body: higher and shorter as a ball
  const glm::vec3 middle(0.0f, kHedgehogBodyHeight, -0.09f);
  const glm::vec3 stretch =
      glm::mix(glm::vec3(1.0f), glm::vec3(0.98f, 1.12f, 0.86f), ball) *
      (1.0f + 0.012f * breath);
  const glm::vec3 center = position_ +
                           kUp * (hop + kScale * (bob + 0.035f * ball)) +
                           turn * (middle * kScale);
  auto matrix = [](const glm::mat3& rotation, glm::vec3 position,
                   glm::vec3 scale) {
    return glm::mat4(glm::vec4(rotation[0] * scale.x, 0.0f),
                     glm::vec4(rotation[1] * scale.y, 0.0f),
                     glm::vec4(rotation[2] * scale.z, 0.0f),
                     glm::vec4(position, 1.0f));
  };
  auto on_body = [&](glm::vec3 point) {
    return center + body_turn * ((point - middle) * stretch * kScale);
  };
  pose.parts.resize(Model::kPartCount);
  pose.parts[Model::kBody] =
      matrix(body_turn, on_body(glm::vec3(0.0f)), stretch * kScale);

  // The head: looks at the bear, sniffs from side to side, and is drawn into
  // the body when it curls up
  const float search = relaxed * std::sin(time_ * 1.9f);
  const float head_yaw = head_yaw_ * (1.0f - curl_) + 0.3f * search +
                         0.12f * turn_ * stride_ - 0.1f * sway;
  const float head_pitch = head_pitch_ * (1.0f - curl_) +
                           relaxed * (in_the_wind ? 0.4f : -0.24f) +
                           0.035f * still * sniff - 0.08f * stride_ +
                           0.03f * stride_ * std::sin(2.0f * cycle);
  const float tilt =
      0.12f * alert_ * still * idle::Wander(time_, seed_) - 0.1f * shake;
  const glm::mat3 head_turn =
      body_turn * glm::mat3_cast(glm::angleAxis(head_yaw, kUp) *
                                 glm::angleAxis(-head_pitch, math::kLeft) *
                                 glm::angleAxis(tilt, math::kForward));
  const float head_size = kScale * (1.0f - 0.35f * ball);
  const glm::vec3 neck =
      on_body(kHedgehogNeck + glm::vec3(0.0f, 0.02f, -0.17f) * ball +
              glm::vec3(0.0f, 0.0f, 0.004f * sniff * still));
  auto on_head = [&](int part) {
    return neck + head_turn * ((joints[part] - kHedgehogNeck) * head_size);
  };
  pose.parts[Model::kHead] = matrix(head_turn, neck, glm::vec3(head_size));
  const float closed = std::max(
      {idle::Blink(time_, seed_), std::min(1.0f, 1.3f * ball), shiver});
  for (int side = 0; side < 2; ++side) {
    const float sign = side == 0 ? 1.0f : -1.0f;
    const int eye = Model::kEyeLeft + side, ear = Model::kEarLeft + side;
    pose.parts[eye] =
        matrix(head_turn, on_head(eye),
               glm::vec3(1.0f, 1.0f - 0.92f * closed, 1.0f) * head_size);
    const float twitch = idle::Pulse(
        time_, 2.7f, 0.18f, seed_ + 31u + static_cast<std::uint32_t>(side));
    const float back = 0.15f + 0.35f * twitch + 0.5f * ball;
    const glm::mat3 ear_turn =
        head_turn *
        glm::mat3_cast(glm::angleAxis(sign * (0.35f + 0.4f * twitch), kUp) *
                       glm::angleAxis(-back, math::kLeft));
    pose.parts[ear] = matrix(ear_turn, on_head(ear), glm::vec3(head_size));
  }

  // The feet, tucked into the ball
  for (int leg = 0; leg < 4; ++leg) {
    const int part = Model::kFootFrontLeft + leg;
    pose.feet[leg] = feet_.GetFoot(leg) + kUp * (0.85f * hop);
    glm::vec3 tucked = on_body(joints[part] * glm::vec3(0.6f, 1.0f, 0.5f) +
                               glm::vec3(0.0f, 0.1f, 0.0f));
    float swing = std::max(feet_.GetSwing(leg), 0.0f);
    float toes_down = 0.7f * std::sin(kPi * swing) * (1.0f - 1.3f * swing) +
                      0.5f * std::min(1.0f, 1.6f * hop);
    glm::mat3 foot_turn =
        turn * glm::mat3_cast(glm::angleAxis(toes_down, math::kLeft));
    pose.parts[part] = matrix(foot_turn, glm::mix(pose.feet[leg], tucked, ball),
                              glm::vec3(kScale * (1.0f - 0.4f * ball)));
  }

  // The spines stand up when it is startled, less while it is a ball
  float startled =
      hop_time_ >= 0.0f
          ? std::sin(kPi * std::min(1.0f, hop_time_ / (0.6f * kHopDuration)))
          : 0.0f;
  pose.bristle = std::max({startled, (0.75f + 0.05f * breath) * ball,
                           0.5f * std::abs(shake), 0.3f * haste_ * alert_});
  return pose;
}

}  // namespace bibo::scene
