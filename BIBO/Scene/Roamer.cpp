#include "Roamer.hpp"

#include <algorithm>

#include "../Util/Math.hpp"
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
// How far it runs at a time when it flees, and how far it looks for a spot at a
// time on its way back to the den
const float kEscapeStep = 4.0f, kReturnStep = 5.0f;
// It does not flee further from its den than this many times its home radius
// (if there is another way)
const float kLeash = 3.0f;
// A bear that is faster than the first speed makes it nervous, at the second
// one it runs away much earlier (this part of the shy distance is added)
const float kCalmSpeed = 4.0f, kFastSpeed = 10.0f, kHasteReach = 0.5f;
// (nothing in the game runs faster than this: the bear was put somewhere else)
const float kTeleportSpeed = 30.0f;
// Seconds until it completely got used to a calm bear, and how much trust it
// needs to stop watching it; then the bear may come this much closer
const float kTrustTime = 12.0f, kTrusting = 0.65f, kTrustReach = 0.35f;
// It climbs this far up a tree, and stays there at least this long
const float kClimbMin = 2.3f, kClimbMax = 3.6f, kClimbTime = 4.0f;
// It stops this far from the bark before it jumps onto a trunk
const float kTrunkGap = 0.45f;
// In a gathering it goes this far at most, and looks at what is there for this
// long (seconds)
const float kGatheredRadius = 1.4f, kGazeMin = 4.0f, kGazeMax = 9.0f;

glm::vec2 Rotate(glm::vec2 v, float angle) {
  return glm::vec2(v.x * std::cos(angle) - v.y * std::sin(angle),
                   v.x * std::sin(angle) + v.y * std::cos(angle));
}
}  // namespace

Roamer::Roamer(const Habits& habits,
               const std::array<glm::vec3, Footwork::kFeet>& feet,
               Ground ground, Path path, Trees trees)
    : habits_(habits),
      ground_(std::move(ground)),
      path_(std::move(path)),
      trees_(std::move(trees)),
      feet_(feet) {}

void Roamer::SetActivity(Activity next) {
  activity_ = next;
  activity_time_ = 0.0f;
}

float Roamer::HomeRadius() const {
  return gathered_ ? kGatheredRadius : habits_.home_radius;
}

void Roamer::Rest() {
  SetActivity(Activity::kResting);
  rest_time_ = Uniform(random_, habits_.rest_min, habits_.rest_max);
  has_target_ = false;
  ++rest_count_;
}

void Roamer::Flee() {
  SetActivity(Activity::kFleeing);
  has_target_ = to_tree_ = tree_tried_ = false;
  alarmed_ = true;
  alarm_time_ = 0.0f;
  trust_ = 0.0f;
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
  yaw_ = Uniform(random_, -kPi, kPi);
  bear_ = last_bear_ = glm::vec3(1e9f);
  seed_ = seed;
  temper_ = Uniform(random_, 0.88f, 1.15f);
  time_ = stride_ = run_ = alert_ = head_yaw_ = head_pitch_ = 0.0f;
  slope_ = lean_ = speed_ = turn_ = climb_blend_ = 0.0f;
  haste_ = trust_ = alarm_time_ = 0.0f;
  gathered_ = false;
  leap_ = glm::vec3(0.0f);
  alarmed_ = to_tree_ = tree_tried_ = false;
  rotation_ = glm::angleAxis(yaw_, kUp);
  feet_.Place({position_, rotation_},
              [this](glm::vec3 foot) { return OntoGround(foot); });
  rest_count_ = static_cast<int>(seed % 2u);
  Rest();
  rest_time_ = Uniform(random_, 0.5f, habits_.rest_min + 1.0f);
  return true;
}

bool Roamer::Gather(glm::vec2 spot, glm::vec3 focus, std::uint32_t seed) {
  if (!Settle(spot, seed)) {
    return false;
  }
  gathered_ = true;
  focus_ = focus;
  yaw_ = std::atan2(focus.x - spot.x, focus.z - spot.y);
  rotation_ = glm::angleAxis(yaw_, kUp);
  feet_.Place({position_, rotation_},
              [this](glm::vec3 foot) { return OntoGround(foot); });
  SetActivity(Activity::kWatching);
  gaze_time_ = Uniform(random_, 0.0f, kGazeMax);
  alert_ = 1.0f;
  return true;
}

void Roamer::Leave() { Reset(); }

void Roamer::Reset() {
  SetActivity(Activity::kAway);
  has_target_ = alarmed_ = gathered_ = false;
  bear_ = last_bear_ = glm::vec3(1e9f);
}

void Roamer::Watch(glm::vec3 bear) { bear_ = bear; }

void Roamer::Alarm(glm::vec3 from) {
  if (activity_ == Activity::kResting || activity_ == Activity::kWalking) {
    SetActivity(Activity::kWatching);
    has_target_ = false;
    alarm_from_ = from;
    alarm_time_ = Uniform(random_, 2.5f, 5.0f);
  }
}

float Roamer::GetShyDistance() const {
  return habits_.shy_distance * temper_ * (1.0f + kHasteReach * haste_) *
         (1.0f - kTrustReach * std::max(0.0f, trust_ - 0.4f) / 0.6f);
}

bool Roamer::Notices(float bear_distance) const {
  if (trust_ > 0.5f) {
    // It knows this bear: only if it runs or comes much closer
    return haste_ > 0.4f || bear_distance < 1.25f * GetShyDistance();
  }
  return bear_distance < habits_.wary_distance * temper_;
}

void Roamer::Sense(float time_delta, float bear_distance) {
  float speed = glm::distance(Flat(bear_), Flat(last_bear_)) / time_delta;
  last_bear_ = bear_;
  float haste = speed < kTeleportSpeed
                    ? glm::smoothstep(kCalmSpeed, kFastSpeed, speed)
                    : 0.0f;
  haste_ = Approach(haste_, haste, 0.15f, time_delta);
  float change = -1.0f / 60.0f;  // it forgets the bear slowly
  if (haste_ > 0.3f) {
    change = -0.7f;
  } else if (bear_distance < 1.3f * habits_.wary_distance &&
             bear_distance > GetShyDistance()) {
    change = 1.0f / kTrustTime;
  }
  trust_ = std::clamp(trust_ + change * time_delta, 0.0f, 1.0f);
  alarm_time_ = std::max(0.0f, alarm_time_ - time_delta);
}

glm::vec3 Roamer::OntoGround(glm::vec3 point) const {
  float height = position_.y;
  ground_(Flat(point), height);
  // (a foot at the edge of a rock does not hang down into the abyss)
  point.y = std::clamp(height, position_.y - 0.4f, position_.y + 0.4f);
  return point;
}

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
  bool far = glm::distance(here, den_) > 1.5f * HomeRadius();
  for (int attempt = 0; attempt < 12; ++attempt) {
    glm::vec2 candidate;
    if (far) {
      // Back towards the den, around what is in the way
      candidate = here + Rotate(glm::normalize(den_ - here),
                                Uniform(random_, -0.2f, 0.2f) *
                                    static_cast<float>(attempt)) *
                             kReturnStep;
    } else {
      float angle = Uniform(random_, 0.0f, 2.0f * kPi);
      float distance = HomeRadius() * std::sqrt(Uniform(random_, 0.0f, 1.0f));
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
  if (trees_ && !tree_tried_) {
    tree_tried_ = true;
    Trunk trunk;
    if (trees_(position_, bear_, trunk)) {
      glm::vec2 out = here - Flat(trunk.base);
      float gap = glm::length(out);
      glm::vec2 foot = Flat(trunk.base) + (gap > 1e-3f ? out / gap : away) *
                                              (trunk.radius + kTrunkGap);
      if (CanGo(here, foot)) {
        trunk_.Start(trunk, position_, Uniform(random_, kClimbMin, kClimbMax));
        target_ = foot;
        has_target_ = to_tree_ = true;
        return true;
      }
    }
  }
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
  // Turns towards the target, slower while it does not look there. It runs away
  // in curves.
  float wanted = std::atan2(to_target.x, to_target.y);
  if (activity_ == Activity::kFleeing && !to_tree_) {
    wanted += habits_.dodge * std::sin(time_ * 8.0f) *
              std::clamp(distance - 1.0f, 0.0f, 1.0f);
  } else if (activity_ == Activity::kWalking) {
    speed *= std::clamp(0.3f + distance, 0.0f, 1.0f);  // it does not stop dead
  }
  float difference = WrapAngle(wanted - yaw_);
  TurnTo(yaw_ + difference, time_delta);
  speed_ = Approach(speed_, speed, 0.07f, time_delta);
  float pace = speed_ * std::clamp(std::cos(difference), 0.0f, 1.0f);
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
  return Step::kMoving;
}

Roamer::Step Roamer::RunAway(float time_delta) {
  // One stretch after the other, without a break
  for (int attempt = 0; attempt < 2; ++attempt) {
    if (!has_target_ && !ChooseEscape()) {
      return Step::kBlocked;
    }
    Step step = Walk(time_delta, habits_.flee_speed);
    if (step == Step::kMoving) {
      return step;
    }
    has_target_ = false;
    if (to_tree_ && step == Step::kArrived) {
      SetActivity(Activity::kClimbing);
      return step;
    }
    to_tree_ = false;  // something is in the way: it runs on along the ground
  }
  return Step::kBlocked;
}

void Roamer::Climb(float time_delta, float bear_distance) {
  bool safe = activity_time_ > kClimbTime &&
              bear_distance > 1.2f * habits_.safe_distance;
  trunk_.Update(time_delta, bear_, safe,
                {.up = 0.8f * habits_.flee_speed,
                 .down = 0.8f * habits_.walk_speed,
                 .around = habits_.walk_speed});
  position_ = trunk_.GetPosition();
  if (trunk_.IsDown()) {
    // Back on the ground at the foot of the tree, it looks away from it
    glm::vec3 out = position_ - trunk_.GetTrunk().base;
    yaw_ = std::atan2(out.x, out.z);
    glm::vec2 foot = Flat(position_) + Flat(GetDirection()) * kTrunkGap;
    float height = trunk_.GetTrunk().base.y;
    ground_(foot, height);
    position_ = glm::vec3(foot.x, height, foot.y);
    ground_height_ = height;
    speed_ = 0.0f;
    to_tree_ = false;
    Rest();
  }
}

void Roamer::MoveBody(float time_delta, glm::vec3 last_position) {
  const bool climbing = activity_ == Activity::kClimbing;
  climb_blend_ =
      Approach(climb_blend_, climbing ? 1.0f : 0.0f, 0.05f, time_delta);
  if (climbing) {
    rotation_ = glm::slerp(rotation_, trunk_.GetRotation(),
                           math::SmoothingFactor(0.045f, time_delta));
    slope_ = lean_ = 0.0f;
  } else {
    glm::quat level = glm::angleAxis(yaw_, kUp);
    glm::quat wanted = level * glm::angleAxis(-slope_, kLeft) *
                       glm::angleAxis(lean_, kForward);
    // (soon after it jumped off a tree it is still turning)
    rotation_ = climb_blend_ > 0.02f
                    ? glm::slerp(rotation_, wanted,
                                 math::SmoothingFactor(0.045f, time_delta))
                    : wanted;
  }
  // A jump (e.g. onto a trunk) is no speed
  glm::vec3 velocity = (position_ - last_position) / time_delta;
  leap_ *= 1.0f - math::SmoothingFactor(0.05f, time_delta);
  if (glm::length(velocity) > 1.5f * habits_.flee_speed) {
    velocity = glm::vec3(0.0f);
    leap_ = last_position - position_;
  }
  Footwork::Gait gait = run_ > 0.5f || climbing ? habits_.run : habits_.walk;
  if (climbing) {
    gait.stride *= 0.6f;
  }
  feet_.Update(time_delta, {position_, rotation_}, velocity, gait,
               [this, climbing](glm::vec3 foot) {
                 return climbing ? trunk_.OntoBark(foot) : OntoGround(foot);
               });
  if (!climbing) {
    // The body is as steep as the ground under its feet
    glm::vec3 ahead = feet_.GetGround(0) + feet_.GetGround(1) -
                      feet_.GetGround(2) - feet_.GetGround(3);
    glm::vec3 aside = feet_.GetGround(0) + feet_.GetGround(2) -
                      feet_.GetGround(1) - feet_.GetGround(3);
    auto angle = [](glm::vec3 v, float most) {
      return std::clamp(std::atan2(v.y, std::max(glm::length(Flat(v)), 1e-3f)),
                        -most, most);
    };
    slope_ = Approach(slope_, angle(ahead, 0.7f), 0.07f, time_delta);
    lean_ = Approach(lean_, 0.8f * angle(aside, 0.5f), 0.07f, time_delta);
  }
}

QuadrupedPose Roamer::BasePose(float scale) const {
  QuadrupedPose pose;
  pose.position = position_ + leap_;
  pose.rotation = rotation_;
  pose.scale = scale;
  PlaceFeet(pose, feet_);
  // It breathes faster when it ran
  pose.breath = (0.012f + 0.012f * run_) * std::sin(time_ * 4.6f);
  pose.blink = idle::Blink(time_, seed_);
  return pose;
}

void Roamer::Update(float time_delta) {
  if (time_delta <= 0.0f || activity_ == Activity::kAway) {
    return;
  }
  time_ += time_delta;
  activity_time_ += time_delta;
  const glm::vec3 last_position = position_;
  const float last_yaw = yaw_;
  // (in a gathering the bear is as good as far away)
  glm::vec3 to_bear = (gathered_ ? focus_ : bear_) - position_;
  const float bear_distance =
      gathered_ ? 1e6f : glm::length(Flat(bear_ - position_));
  Sense(time_delta, bear_distance);

  if (activity_ != Activity::kFleeing && activity_ != Activity::kClimbing &&
      bear_distance < GetShyDistance()) {
    Flee();
  } else if ((activity_ == Activity::kResting ||
              activity_ == Activity::kWalking) &&
             Notices(bear_distance)) {
    SetActivity(Activity::kWatching);
    has_target_ = false;
  }

  // What it looks at when it is alert: the bear, or where the alarm came from
  if (alarm_time_ > 0.0f && !Notices(bear_distance)) {
    to_bear = alarm_from_ + kUp * habits_.head_height - position_;
  }
  const float bear_yaw = std::atan2(to_bear.x, to_bear.z);

  bool moving = false;
  switch (activity_) {
    case Activity::kResting:
      if (activity_time_ > rest_time_) {
        if (gathered_ && rest_count_ % 3 != 0) {
          SetActivity(Activity::kWatching);
          gaze_time_ = Uniform(random_, kGazeMin, kGazeMax);
        } else if (ChooseTarget()) {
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
      if (gathered_) {
        if (activity_time_ > gaze_time_) {
          Rest();
        }
        break;
      }
      // Until the bear is clearly gone, or it got used to it
      if (activity_time_ > 1.5f && alarm_time_ <= 0.0f &&
          (bear_distance > 1.2f * habits_.wary_distance ||
           (trust_ > kTrusting && !Notices(bear_distance)))) {
        Rest();
      }
      break;
    case Activity::kFleeing:
      if (bear_distance >
              std::max(habits_.safe_distance, 1.2f * GetShyDistance()) &&
          !to_tree_) {
        SetActivity(Activity::kWatching);
        break;
      }
      moving = RunAway(time_delta) == Step::kMoving;
      if (!moving && activity_ == Activity::kFleeing) {
        TurnTo(bear_yaw, time_delta);  // cornered: it faces the bear
      }
      break;
    case Activity::kClimbing:
      Climb(time_delta, bear_distance);
      moving = glm::distance(position_, last_position) > 0.2f * time_delta;
      break;
    case Activity::kAway:
      break;
  }

  stride_ = Approach(stride_, moving ? 1.0f : 0.0f, 0.08f, time_delta);
  run_ = Approach(run_, activity_ == Activity::kFleeing ? 1.0f : 0.0f, 0.1f,
                  time_delta);
  alert_ = Approach(alert_, activity_ == Activity::kWatching ? 1.0f : 0.0f,
                    0.12f, time_delta);
  if (!moving) {
    speed_ = 0.0f;
  }
  if (activity_ != Activity::kClimbing) {
    turn_ = Approach(turn_, WrapAngle(yaw_ - last_yaw) / time_delta, 0.06f,
                     time_delta);
  }
  MoveBody(time_delta, last_position);

  // The head looks at the bear while it watches it, also from the tree
  float look_yaw = 0.0f, look_pitch = 0.0f;
  if (activity_ == Activity::kWatching || activity_ == Activity::kClimbing) {
    glm::vec3 direction = glm::inverse(rotation_) * to_bear;
    look_yaw = std::atan2(direction.x, direction.z);
    look_pitch = std::atan2(direction.y - habits_.head_height,
                            std::max(glm::length(Flat(direction)), 0.5f));
  }
  head_yaw_ =
      Approach(head_yaw_, std::clamp(look_yaw, -1.0f, 1.0f), 0.12f, time_delta);
  head_pitch_ = Approach(head_pitch_, std::clamp(look_pitch, -0.4f, 0.6f),
                         0.12f, time_delta);
  Animate(time_delta);
}

}  // namespace bibo::scene
