#include "Roamer.hpp"

#include <algorithm>
#include <glm/gtc/constants.hpp>

namespace bibo::scene {

namespace {
const float kPi = glm::pi<float>();
// How far it runs at a time when it flees, and how far it looks for a spot at a
// time on its way back to the den
const float kEscapeStep = 4.0f, kReturnStep = 5.0f;
// It does not flee further from its den than this many times its home radius
// (if there is another way)
const float kLeash = 3.0f;

float WrapAngle(float angle) { return std::remainder(angle, 2.0f * kPi); }

float Approach(float value, float target, float half_life, float time_delta) {
  return value + (target - value) * (1.0f - std::exp2(-time_delta / half_life));
}

glm::vec2 Rotate(glm::vec2 v, float angle) {
  return glm::vec2(v.x * std::cos(angle) - v.y * std::sin(angle),
                   v.x * std::sin(angle) + v.y * std::cos(angle));
}
}  // namespace

Roamer::Roamer(const Habits& habits, Ground ground, Path path)
    : habits_(habits), ground_(std::move(ground)), path_(std::move(path)) {}

float Roamer::Uniform(float from, float to) {
  return from + (to - from) * static_cast<float>(random_() >> 8) *
                    (1.0f / 16777216.0f);
}

float Roamer::GetGaitCycle() const { return 2.0f * kPi * gait_phase_; }

void Roamer::SetActivity(Activity next) {
  activity_ = next;
  activity_time_ = 0.0f;
}

void Roamer::Rest() {
  SetActivity(Activity::kResting);
  rest_time_ = Uniform(habits_.rest_min, habits_.rest_max);
  has_target_ = false;
  ++rest_count_;
}

bool Roamer::Settle(glm::vec2 den, std::uint32_t seed) {
  float height = 0.0f;
  if (!ground_(den, height)) {
    return false;
  }
  random_.seed(seed);
  den_ = den;
  position_ = glm::vec3(den.x, height, den.y);
  ground_height_ = height;
  yaw_ = Uniform(-kPi, kPi);
  bear_ = glm::vec3(1e9f);
  time_ = gait_phase_ = stride_ = run_ = alert_ = head_yaw_ = head_pitch_ =
      0.0f;
  rest_count_ = static_cast<int>(seed % 2u);
  Rest();
  rest_time_ = Uniform(0.5f, habits_.rest_min + 1.0f);
  return true;
}

void Roamer::Leave() { Reset(); }

void Roamer::Reset() {
  SetActivity(Activity::kAway);
  has_target_ = false;
  bear_ = glm::vec3(1e9f);
}

void Roamer::Watch(glm::vec3 bear) { bear_ = bear; }

void Roamer::TurnTo(float wanted_yaw, float time_delta) {
  float turn = WrapAngle(wanted_yaw - yaw_);
  float step = habits_.turn_rate * time_delta;
  yaw_ = WrapAngle(yaw_ + std::clamp(turn, -step, step));
}

bool Roamer::CanGo(glm::vec2 from, glm::vec2 to) const {
  float length = glm::distance(from, to);
  float steps = std::max(1.0f, std::ceil(length));
  float last = 0.0f;
  if (!ground_(from, last)) {
    return false;
  }
  const float start = last;
  for (float k = 1.0f; k <= steps; k += 1.0f) {
    float height;
    if (!ground_(glm::mix(from, to, k / steps), height) ||
        std::abs(height - last) > habits_.max_slope * length / steps) {
      return false;
    }
    last = height;
  }
  return !path_ ||
         path_(glm::vec3(from.x, start, from.y), glm::vec3(to.x, last, to.y));
}

bool Roamer::ChooseTarget() {
  glm::vec2 here(position_.x, position_.z);
  bool far = glm::distance(here, den_) > 1.5f * habits_.home_radius;
  for (int attempt = 0; attempt < 12; ++attempt) {
    glm::vec2 candidate;
    if (far) {
      // Back towards the den, around what is in the way
      candidate =
          here + Rotate(glm::normalize(den_ - here),
                        Uniform(-0.2f, 0.2f) * static_cast<float>(attempt)) *
                     kReturnStep;
    } else {
      float angle = Uniform(0.0f, 2.0f * kPi);
      float distance = habits_.home_radius * std::sqrt(Uniform(0.0f, 1.0f));
      candidate = den_ + distance * glm::vec2(std::cos(angle), std::sin(angle));
    }
    if (glm::distance(candidate, here) > 1.5f && CanGo(here, candidate)) {
      target_ = candidate;
      has_target_ = true;
      return true;
    }
  }
  return false;
}

bool Roamer::ChooseEscape() {
  glm::vec2 here(position_.x, position_.z);
  glm::vec2 from_bear = here - glm::vec2(bear_.x, bear_.z);
  float distance = glm::length(from_bear);
  glm::vec2 away = distance > 1e-3f ? from_bear / distance
                                    : glm::vec2(std::sin(yaw_), std::cos(yaw_));
  // Not too far from the den first, then anywhere
  for (bool leashed : {true, false}) {
    for (float turn : {0.0f, 0.5f, -0.5f, 1.0f, -1.0f, 1.5f, -1.5f}) {
      glm::vec2 candidate = here + Rotate(away, turn) * kEscapeStep;
      if (leashed &&
          glm::distance(candidate, den_) > kLeash * habits_.home_radius) {
        continue;
      }
      if (CanGo(here, candidate)) {
        target_ = candidate;
        has_target_ = true;
        return true;
      }
    }
  }
  return false;
}

Roamer::Step Roamer::Walk(float time_delta, float speed) {
  glm::vec2 here(position_.x, position_.z);
  glm::vec2 to_target = target_ - here;
  float distance = glm::length(to_target);
  if (distance < 0.3f) {
    return Step::kArrived;
  }
  // Turns towards the target, slower while it does not look there
  float difference = WrapAngle(std::atan2(to_target.x, to_target.y) - yaw_);
  TurnTo(yaw_ + difference, time_delta);
  float pace = speed * std::clamp(std::cos(difference), 0.0f, 1.0f);
  float length = std::min(pace * time_delta, distance);
  glm::vec2 next = here + glm::vec2(std::sin(yaw_), std::cos(yaw_)) * length;
  float height;
  if (!ground_(next, height) ||
      std::abs(height - ground_height_) > habits_.max_slope * length + 0.02f) {
    return Step::kBlocked;  // e.g. the water or a steep bank
  }
  ground_height_ = height;
  position_ = glm::vec3(
      next.x,
      position_.y + (height - position_.y) * std::min(1.0f, time_delta * 12.0f),
      next.y);
  // Longer strides when it runs
  gait_phase_ += length / (habits_.stride_length * (1.0f + run_));
  return Step::kMoving;
}

void Roamer::Update(float time_delta) {
  if (time_delta <= 0.0f || activity_ == Activity::kAway) {
    return;
  }
  time_ += time_delta;
  activity_time_ += time_delta;
  glm::vec3 to_bear = bear_ - position_;
  float bear_distance = glm::length(glm::vec2(to_bear.x, to_bear.z));
  float bear_yaw = std::atan2(to_bear.x, to_bear.z);

  if (activity_ != Activity::kFleeing && bear_distance < habits_.shy_distance) {
    SetActivity(Activity::kFleeing);
    has_target_ = false;
  } else if ((activity_ == Activity::kResting ||
              activity_ == Activity::kWalking) &&
             bear_distance < habits_.wary_distance) {
    SetActivity(Activity::kWatching);
    has_target_ = false;
  }

  bool moving = false;
  switch (activity_) {
    case Activity::kResting:
      if (activity_time_ > rest_time_) {
        if (ChooseTarget()) {
          SetActivity(Activity::kWalking);
        } else {
          rest_time_ = activity_time_ + 1.0f;  // tries again soon
        }
      }
      break;
    case Activity::kWalking:
      moving = Walk(time_delta, habits_.walk_speed) == Step::kMoving;
      if (!moving) {
        Rest();
      }
      break;
    case Activity::kWatching:
      TurnTo(bear_yaw, time_delta);
      // Until the bear is clearly gone
      if (bear_distance > 1.15f * habits_.wary_distance &&
          activity_time_ > 1.5f) {
        Rest();
      }
      break;
    case Activity::kFleeing:
      if (bear_distance > habits_.safe_distance) {
        SetActivity(Activity::kWatching);
        break;
      }
      if (!has_target_) {
        ChooseEscape();
      }
      if (has_target_) {
        moving = Walk(time_delta, habits_.flee_speed) == Step::kMoving;
        has_target_ = moving;  // there, or blocked: another way
      } else {
        TurnTo(bear_yaw, time_delta);  // cornered: it faces the bear
      }
      break;
    case Activity::kAway:
      break;
  }

  stride_ = Approach(stride_, moving ? 1.0f : 0.0f, 0.08f, time_delta);
  run_ = Approach(run_, activity_ == Activity::kFleeing ? 1.0f : 0.0f, 0.1f,
                  time_delta);
  alert_ = Approach(alert_, activity_ == Activity::kWatching ? 1.0f : 0.0f,
                    0.12f, time_delta);
  gait_phase_ -= std::floor(gait_phase_);

  // The head looks at the bear while it watches it
  float look_yaw = 0.0f, look_pitch = 0.0f;
  if (activity_ == Activity::kWatching) {
    look_yaw = WrapAngle(bear_yaw - yaw_);
    look_pitch = std::atan2(to_bear.y - habits_.head_height,
                            std::max(bear_distance, 0.5f));
  }
  head_yaw_ =
      Approach(head_yaw_, std::clamp(look_yaw, -1.0f, 1.0f), 0.12f, time_delta);
  head_pitch_ = Approach(head_pitch_, std::clamp(look_pitch, -0.4f, 0.6f),
                         0.12f, time_delta);
  Animate(time_delta);
}

}  // namespace bibo::scene
