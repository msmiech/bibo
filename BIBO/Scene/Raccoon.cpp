#include "Raccoon.hpp"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

#include "../Util/Math.hpp"
#include "RaccoonModel.hpp"

namespace bibo::scene {

using math::Approach;
using math::Envelope;
using math::kForward;
using math::kPi;
using math::kTau;
using math::kUp;
using math::Smooth;
using math::Uniform;
using math::WrapAngle;

namespace {
const float kTurnRate = 4.0f;  // radians per second
// Upright it leans back this far (radians), sitting a bit less; its hips are
// this much lower then (model units), sitting even lower
const float kRearAngle = 1.15f, kSitUpright = 0.85f, kHipDrop = 0.085f,
            kSitDrop = 0.03f;
// The hind feet stand this far in front of the hips when it is upright
const float kFeetForward = 0.1f;
// It waits a bit less upright than it cheers, and leans into it when it pushes
const float kWaitUpright = 0.92f, kPushUpright = 0.72f;
// It goes on when the spot it was sent to is this far away again
const float kFollowGap = 1.2f;
// Cosine of the angle to where it goes: from there on it walks straight ahead
const float kFacing = 0.98f;
const float kSoundDuration = 0.15f;
const float kHopDuration = 0.35f, kHopHeight = 0.18f;
const float kJumpDuration = 0.6f, kJumpHeight = 0.55f;
const float kSpinDuration = 0.62f, kSpinHeight = 0.4f;
// Height of the marker above the face (world units)
const float kMarkerHeight = 1.0f;

// Advances a timer of an animation, -1 when it is over
void Advance(float& timer, float duration, float time_delta) {
  if (timer >= 0.0f) {
    timer += time_delta;
    if (timer > duration) {
      timer = -1.0f;
    }
  }
}

float DurationOf(Raccoon::Act act) {
  switch (act) {
    case Raccoon::Act::kWave:
      return 1.7f;
    case Raccoon::Act::kClap:
      return 1.8f;
    case Raccoon::Act::kPunch:
      return 1.4f;
    case Raccoon::Act::kSpin:
      return kSpinDuration;
    case Raccoon::Act::kWash:
      return 2.6f;
    case Raccoon::Act::kRubBelly:
      return 2.8f;
    case Raccoon::Act::kYawn:
      return 2.0f;
    case Raccoon::Act::kGreet:
      return 1.6f;
    case Raccoon::Act::kNone:
      break;
  }
  return 0.0f;
}

std::array<glm::vec3, 4> Feet() {
  std::array<glm::vec3, 4> feet = RaccoonModel::Skeleton().Feet();
  for (glm::vec3& foot : feet) {
    foot *= Raccoon::kScale;
  }
  return feet;
}

// It trots: diagonal pairs of legs step together
const Footwork::Gait kTrot = {.offsets = {0.0f, 0.5f, 0.52f, 0.02f},
                              .duty = 0.46f,
                              .stride = 0.44f * Raccoon::kScale,
                              .lift = 0.06f * Raccoon::kScale};

float Arc(float timer, float duration, float height) {
  if (timer < 0.0f) {
    return 0.0f;
  }
  float t = timer / duration;
  return 4.0f * height * t * (1.0f - t);
}
}  // namespace

Raccoon::Raccoon(Ground ground, std::uint32_t seed, float girth)
    : ground_(std::move(ground)), seed_(seed), girth_(girth), feet_(Feet()) {
  Reset();
}

void Raccoon::Reset() {
  random_.seed(seed_);
  time_ = activity_time_ = 0.0f;
  talking_ = pushing_ = blocked_ = false;
  push_blend_ = talk_blend_ = mouth_ = nod_ = stride_ = speed_ = turn_ =
      head_yaw_ = head_pitch_ = 0.0f;
  mouth_time_ = hop_time_ = jump_time_ = -1.0f;
  next_hop_ = Uniform(random_, 0.3f, 1.0f);
  next_act_ = Uniform(random_, 3.0f, 6.0f);
  act_ = Act::kNone;
  act_time_ = 0.0f;
  attentive_ = false;
  tail_side_.Reset();
  chatters_ = 0;
  if (sits_) {
    position_ = home_;
    yaw_ = std::atan2(home_direction_.x, home_direction_.z);
    rear_ = kSitUpright;
    activity_ = Activity::kSitting;
    feet_.Place({position_, glm::angleAxis(yaw_, kUp)},
                [](glm::vec3 foot) { return foot; });
  } else {
    rear_ = 0.0f;
    activity_ = Activity::kHidden;
  }
}

void Raccoon::SetActivity(Activity next) {
  activity_ = next;
  activity_time_ = 0.0f;
}

void Raccoon::StartAct(Act act) {
  act_ = act;
  act_time_ = 0.0f;
  if (act == Act::kSpin) {
    mouth_time_ = 0.0f;
    ++chatters_;
  }
}

void Raccoon::ChooseAct() {
  act_ = Act::kNone;
  float choice = Uniform(random_, 0.0f, 1.0f);
  if (activity_ == Activity::kCheering) {
    StartAct(choice < 0.4f    ? Act::kWave
             : choice < 0.68f ? Act::kClap
             : choice < 0.88f ? Act::kPunch
                              : Act::kSpin);
  } else if (activity_ == Activity::kSitting && !talking_) {
    StartAct(choice < 0.5f    ? Act::kWash
             : choice < 0.78f ? Act::kRubBelly
                              : Act::kYawn);
  } else if (activity_ == Activity::kWaiting && !talking_ && !pushing_) {
    StartAct(choice < 0.7f ? Act::kGreet : Act::kWave);
  }
}

float Raccoon::Doing(Act act) const {
  return act_ == act ? Envelope(act_time_, DurationOf(act), 0.28f) : 0.0f;
}

float Raccoon::GetLift() const {
  return Arc(hop_time_, kHopDuration, kHopHeight) +
         Arc(jump_time_, kJumpDuration, kJumpHeight) +
         Arc(act_ == Act::kSpin ? act_time_ : -1.0f, kSpinDuration,
             kSpinHeight);
}

float Raccoon::GetSpin() const {
  return act_ == Act::kSpin ? kTau * Smooth(act_time_ / kSpinDuration) : 0.0f;
}

void Raccoon::AppearAt(glm::vec2 position, glm::vec2 look_at) {
  float height = 0.0f;
  ground_(position, height);
  origin_ = target_ = position;
  position_ = glm::vec3(position.x, height, position.y);
  yaw_ = std::atan2(look_at.x - position.x, look_at.y - position.y);
  rear_ = 0.0f;
  hop_time_ = jump_time_ = -1.0f;
  act_ = Act::kNone;
  next_act_ = 0.0f;  // it starts to cheer as soon as it is there
  speed_ = turn_ = 0.0f;
  feet_.Place({position_, glm::angleAxis(yaw_, kUp)},
              [](glm::vec3 foot) { return foot; });
  SetActivity(Activity::kWaiting);
}

void Raccoon::ComeAndCheer(glm::vec2 from, glm::vec2 spot) {
  AppearAt(from, spot);
  target_ = spot;
  SetActivity(Activity::kComing);
}

void Raccoon::GoTo(glm::vec2 spot, float speed) {
  if (!IsVisible()) {
    return;
  }
  target_ = spot;
  going_speed_ = speed;
  if (activity_ == Activity::kGoing) {
    return;
  }
  const float gap = glm::distance(spot, math::Flat(position_));
  if (activity_ != Activity::kWaiting) {
    SetActivity(Activity::kWaiting);
  }
  if (blocked_ && glm::distance(spot, blocked_spot_) < kFollowGap) {
    return;
  }
  if (gap > kFollowGap) {
    blocked_ = false;
    act_ = Act::kNone;
    SetActivity(Activity::kGoing);
  }
}

void Raccoon::LeaveTo(glm::vec2 woods) {
  if (IsVisible()) {
    origin_ = target_ = woods;
    act_ = Act::kNone;
    pushing_ = false;
    SetActivity(Activity::kLeaving);
  }
}

void Raccoon::Leave() {
  if (activity_ == Activity::kComing || activity_ == Activity::kCheering) {
    target_ = origin_;
    act_ = Act::kNone;
    SetActivity(Activity::kLeaving);
  }
}

void Raccoon::SitAt(glm::vec3 position, glm::vec3 direction) {
  home_ = position;
  glm::vec3 flat(direction.x, 0.0f, direction.z);
  home_direction_ = glm::length(flat) > 1e-6f ? glm::normalize(flat) : kForward;
  sits_ = true;
  Reset();
}

void Raccoon::Cheer() {
  if (IsVisible() && jump_time_ < 0.0f) {
    jump_time_ = 0.0f;
    act_ = Act::kNone;
    mouth_time_ = 0.0f;
    ++chatters_;
  }
}

void Raccoon::SetTalking(bool talking) {
  this->talking_ = talking;
  if (talking) {
    act_ = Act::kNone;
  }
}

void Raccoon::Speak() {
  mouth_time_ = 0.0f;
  ++chatters_;
}

int Raccoon::TakeChatters() {
  int result = chatters_;
  chatters_ = 0;
  return result;
}

void Raccoon::TurnTo(float wanted_yaw, float rate, float time_delta) {
  float turn = WrapAngle(wanted_yaw - yaw_);
  yaw_ =
      WrapAngle(yaw_ + std::clamp(turn, -rate * time_delta, rate * time_delta));
}

bool Raccoon::Walk(float time_delta, float speed) {
  glm::vec2 here(position_.x, position_.z);
  glm::vec2 to_target = target_ - here;
  float distance = glm::length(to_target);
  if (distance < 0.25f) {
    return true;
  }
  // Turns towards the target, slower while it does not look there; it slows
  // down before it gets there
  float difference = WrapAngle(std::atan2(to_target.x, to_target.y) - yaw_);
  TurnTo(yaw_ + difference, kTurnRate, time_delta);
  speed_ = Approach(speed_, speed, 0.1f, time_delta);
  float pace = speed_ * std::clamp(std::cos(difference), 0.0f, 1.0f) *
               std::clamp(0.4f + distance / 2.0f, 0.0f, 1.0f);
  glm::vec2 next = here + glm::vec2(std::sin(yaw_), std::cos(yaw_)) *
                              std::min(pace * time_delta, distance);
  float height;
  if (!ground_(next, height)) {
    // E.g. the water: it stays where it is, but it may still be turning away
    // from it
    return std::cos(difference) > kFacing;
  }
  position_ = glm::vec3(
      next.x,
      position_.y + (height - position_.y) * std::min(1.0f, time_delta * 12.0f),
      next.y);
  return false;
}

void Raccoon::Update(float time_delta, glm::vec3 bear) {
  if (time_delta <= 0.0f || activity_ == Activity::kHidden) {
    return;
  }
  time_ += time_delta;
  activity_time_ += time_delta;
  const glm::vec3 last_position = position_;
  const float last_yaw = yaw_;
  glm::vec3 to_bear = bear - position_;
  float bear_distance = glm::length(glm::vec2(to_bear.x, to_bear.z));
  float bear_yaw = std::atan2(to_bear.x, to_bear.z);

  bool walking = false;
  float upright = 0.0f;
  bool attentive = false;
  if (act_ != Act::kNone) {
    act_time_ += time_delta;
    if (act_time_ > DurationOf(act_)) {
      act_ = Act::kNone;
    }
  }
  switch (activity_) {
    case Activity::kComing:
      walking = !Walk(time_delta, kTrotSpeed);
      if (!walking) {
        SetActivity(Activity::kCheering);
      }
      break;
    case Activity::kLeaving:
      walking = !Walk(time_delta, 1.3f * kTrotSpeed);
      if (!walking) {
        SetActivity(Activity::kHidden);
        return;
      }
      break;
    case Activity::kCheering:
      // Upright, turned to the bear, it hops and chatters every now and then
      upright = 1.0f;
      attentive = true;
      TurnTo(bear_yaw, 0.6f * kTurnRate, time_delta);
      next_hop_ -= time_delta;
      if (next_hop_ <= 0.0f && hop_time_ < 0.0f && jump_time_ < 0.0f &&
          act_ != Act::kSpin) {
        hop_time_ = 0.0f;
        mouth_time_ = 0.0f;
        ++chatters_;
        next_hop_ = Uniform(random_, 0.6f, 1.6f);
      }
      // One way to cheer after the other
      if (act_ == Act::kNone && rear_ > 0.9f && jump_time_ < 0.0f &&
          hop_time_ < 0.0f) {
        next_act_ -= time_delta;
        if (next_act_ <= 0.0f) {
          ChooseAct();
          next_act_ = Uniform(random_, 0.0f, 0.3f);
        }
      }
      break;
    case Activity::kSitting:
      upright = kSitUpright;
      attentive = talking_ || bear_distance < kAttentionDistance;
      TurnTo(attentive && bear_distance > 0.1f
                 ? bear_yaw
                 : std::atan2(home_direction_.x, home_direction_.z),
             0.5f * kTurnRate, time_delta);
      // It waves when the bear comes; between the conversations it washes its
      // paws, rubs its belly or yawns
      if (attentive && !attentive_ && !talking_ && jump_time_ < 0.0f) {
        StartAct(Act::kGreet);
      } else if (act_ == Act::kNone && !talking_) {
        next_act_ -= time_delta;
        if (next_act_ <= 0.0f) {
          ChooseAct();
          next_act_ = Uniform(random_, 3.0f, 7.0f);
        }
      }
      break;
    case Activity::kGoing:
      walking = !Walk(time_delta, going_speed_);
      if (!walking) {
        blocked_ = glm::distance(target_, math::Flat(position_)) > kFollowGap;
        blocked_spot_ = target_;
        SetActivity(Activity::kWaiting);
        next_act_ = Uniform(random_, 0.4f, 2.0f);
      }
      break;
    case Activity::kWaiting:
      upright = pushing_ ? kPushUpright : kWaitUpright;
      attentive = true;
      TurnTo(bear_yaw, kTurnRate, time_delta);
      // It waves every now and then: come on!
      if (act_ == Act::kNone && !talking_ && jump_time_ < 0.0f) {
        next_act_ -= time_delta;
        if (next_act_ <= 0.0f) {
          ChooseAct();
          next_act_ = Uniform(random_, 2.0f, 5.0f);
        }
      }
      break;
    case Activity::kHidden:
      break;
  }
  push_blend_ = Approach(
      push_blend_,
      pushing_ && activity_ == Activity::kWaiting && jump_time_ < 0.0f ? 1.0f
                                                                       : 0.0f,
      0.15f, time_delta);
  attentive_ = attentive;
  Advance(hop_time_, kHopDuration, time_delta);
  Advance(jump_time_, kJumpDuration, time_delta);
  rear_ = Approach(rear_, upright, 0.12f, time_delta);
  stride_ = Approach(stride_, walking ? 1.0f : 0.0f, 0.08f, time_delta);
  if (!walking) {
    speed_ = 0.0f;
  }
  turn_ = Approach(turn_, WrapAngle(yaw_ - last_yaw) / time_delta, 0.08f,
                   time_delta);
  tail_side_.Update(-0.12f * turn_, time_delta);
  // The feet: they step when it walks or turns, and are under it in the air
  auto onto_ground = [this](glm::vec3 foot) {
    float height = position_.y;
    ground_(glm::vec2(foot.x, foot.z), height);
    foot.y = std::clamp(height, position_.y - 0.4f, position_.y + 0.4f);
    return foot;
  };
  Footwork::Body body{position_, glm::angleAxis(yaw_, kUp)};
  if (GetLift() > 0.0f) {
    feet_.Place(body, onto_ground);
  } else {
    feet_.Update(time_delta, body, (position_ - last_position) / time_delta,
                 kTrot, onto_ground);
  }
  talk_blend_ = Approach(talk_blend_, talking_ ? 1.0f : 0.0f, 0.2f, time_delta);

  // The head looks at the bear, otherwise ahead and around a bit
  float look_yaw = 0.0f, look_pitch = 0.0f;
  if (attentive) {
    glm::vec3 from_face = bear - GetFacePosition();
    look_yaw = WrapAngle(std::atan2(from_face.x, from_face.z) - yaw_);
    look_pitch = std::atan2(from_face.y,
                            glm::length(glm::vec2(from_face.x, from_face.z)));
  } else if (!walking) {
    look_yaw = 0.6f * std::sin(time_ * 0.43f) * std::sin(time_ * 0.17f + 2.0f);
    look_pitch = 0.1f * std::sin(time_ * 0.29f);
  }
  head_yaw_ =
      Approach(head_yaw_, std::clamp(look_yaw, -1.0f, 1.0f), 0.12f, time_delta);
  head_pitch_ = Approach(head_pitch_, std::clamp(look_pitch, -0.5f, 0.6f),
                         0.12f, time_delta);

  Advance(mouth_time_, kSoundDuration, time_delta);
  float sound =
      mouth_time_ >= 0.0f ? std::sin(kPi * mouth_time_ / kSoundDuration) : 0.0f;
  nod_ = 0.08f * sound;
  float busy = 0.15f * Doing(Act::kWash) * std::abs(std::sin(time_ * 9.0f));
  // (a big yawn: slowly open, quickly closed)
  float yawn =
      act_ == Act::kYawn
          ? Envelope(act_time_ - 0.25f, DurationOf(Act::kYawn) - 0.4f, 0.55f)
          : 0.0f;
  mouth_ = std::max({sound, busy, yawn});
}

glm::vec3 Raccoon::GetFacePosition() const {
  std::vector<glm::mat4> pose = GetPose();
  return glm::vec3(pose[RaccoonModel::kHead] *
                   glm::vec4(0.0f, 0.075f, 0.15f, 1.0f));
}

glm::vec3 Raccoon::GetMarkerPosition() const {
  return GetFacePosition() +
         kUp * (kMarkerHeight + 0.07f * std::sin(time_ * 2.2f));
}

glm::quat Raccoon::GetMarkerRotation() const {
  return glm::angleAxis(time_ * 1.3f, kUp);
}

glm::vec3 Raccoon::GetColliderCenter() const {
  return position_ + kUp * (0.3f * kScale);
}

float Raccoon::GetColliderRadius() const {
  return 0.24f * kScale * std::sqrt(girth_);
}

std::vector<glm::mat4> Raccoon::GetPose() const {
  const QuadrupedSkeleton& skeleton = RaccoonModel::Skeleton();
  const float upright = Smooth(rear_);
  const float sitting =
      activity_ == Activity::kSitting ? Smooth(rear_ / kSitUpright) : 0.0f;
  const float cycle = kTau * feet_.GetPhase();
  const float jump = Envelope(jump_time_, kJumpDuration, 0.12f);
  const float washing = Doing(Act::kWash), yawn = Doing(Act::kYawn),
              rubbing = Doing(Act::kRubBelly), clapping = Doing(Act::kClap),
              punching = Doing(Act::kPunch), greeting = Doing(Act::kGreet);
  const float waving = std::max(Doing(Act::kWave), Doing(Act::kSpin));
  const float lift = GetLift();

  QuadrupedPose pose;
  pose.position = position_ + kUp * lift;
  pose.rotation = glm::angleAxis(yaw_ + GetSpin(), kUp);
  pose.scale = kScale;
  PlaceFeet(pose, feet_);

  // Trotting it bobs with every step, the hips swing and the back bends. The
  // body turns up around the hips when it rears up, they come down when it sits
  // on its haunches; it dances from one foot to the other while it cheers.
  const float dance = activity_ == Activity::kCheering && lift <= 0.0f
                          ? upright * std::sin(time_ * 5.2f)
                          : 0.0f;
  pose.breath = 0.014f * std::sin(time_ * 2.3f) + 0.05f * yawn;
  pose.pitch = kRearAngle * upright + 0.12f * jump + 0.08f * yawn -
               0.06f * washing + 0.03f * talk_blend_ * std::sin(time_ * 1.4f) -
               stride_ * 0.04f * std::sin(2.0f * cycle);
  pose.arch = 0.1f * upright + 0.14f * washing - 0.12f * yawn - 0.12f * jump +
              stride_ * 0.05f * std::cos(2.0f * cycle);
  pose.sway = stride_ * 0.07f * std::sin(cycle) + 0.1f * dance;
  pose.bend = -stride_ * 0.1f * std::sin(cycle) + 0.1f * turn_ * stride_ -
              0.12f * dance;
  pose.roll = stride_ * 0.04f * std::sin(cycle + 0.6f) +
              0.05f * push_blend_ * std::sin(time_ * 5.0f);
  pose.shift = glm::vec3(0.018f * dance,
                         -kHipDrop * upright - kSitDrop * sitting +
                             stride_ * 0.016f * std::abs(std::sin(cycle)) -
                             0.012f * std::abs(dance),
                         0.0f);

  // The head stays about level and looks around (it nods with its sounds, goes
  // down to its paws while it washes them and back when it yawns)
  pose.head_yaw = head_yaw_ + 0.05f * turn_ * stride_;
  pose.head_pitch = head_pitch_ - nod_ - 0.32f * washing - 0.25f * rubbing +
                    0.4f * yawn - 0.05f * stride_ -
                    0.08f * talk_blend_ * std::sin(time_ * 1.9f);
  pose.head_roll = 0.1f * dance +
                   (0.14f * talk_blend_ + 0.07f * upright) *
                       idle::Wander(1.3f * time_, seed_) +
                   0.12f * greeting;
  pose.mouth = mouth_;
  pose.blink =
      std::max({idle::Blink(time_, seed_), 0.95f * yawn, 0.6f * rubbing});
  for (std::uint32_t side = 0; side < 2; ++side) {
    float twitch = idle::Pulse(time_, 2.9f, 0.18f, seed_ + 23u + side);
    pose.ears[side].back = 0.45f * twitch + 0.35f * yawn + 0.25f * stride_;
    pose.ears[side].out = 0.35f * twitch + 0.15f * talk_blend_;
  }

  // The tail hangs a bit when it trots, swings from side to side and lies on
  // the ground behind it when it is upright
  for (int i = 0; i < 3; ++i) {
    float lag = 0.8f * static_cast<float>(i);
    pose.tail[i].yaw =
        (0.07f + 0.1f * upright + 0.05f * stride_ + 0.1f * std::abs(dance)) *
            std::sin(time_ * (2.0f + 3.0f * (upright - sitting)) - lag) +
        0.5f * tail_side_.Get();
    pose.tail[i].lift = stride_ * 0.07f * std::sin(2.0f * cycle - lag) +
                        (i == 0 ? -0.2f : 0.1f) + 0.14f * upright * (1 - i);
  }

  for (int side = 0; side < 2; ++side) {
    const float sign = side == 0 ? 1.0f : -1.0f;
    const float phase = side == 0 ? 0.0f : kPi;
    QuadrupedPose::Leg& arm = pose.legs[side];
    // Upright the front paws are free: they hang in front of its chest (whose
    // front points down when it stands on all fours: -y is ahead of it now, +z
    // is up), where they go from there depends on what it does
    const glm::vec3 shoulder = skeleton.shoulder;
    glm::vec3 reach = shoulder + glm::vec3(-0.01f, -0.15f, -0.06f);
    float pitch = -1.1f, turn = 0.15f;
    auto blend = [&](float weight, glm::vec3 to, float to_pitch,
                     float to_turn) {
      reach = glm::mix(reach, to, weight);
      pitch = glm::mix(pitch, to_pitch, weight);
      turn = glm::mix(turn, to_turn, weight);
    };
    // It talks with its paws, one after the other
    const float beat = time_ * 3.1f + phase * 0.7f;
    blend(talk_blend_,
          shoulder + glm::vec3(0.03f + 0.05f * std::sin(0.7f * beat), -0.2f,
                               0.02f + 0.08f * std::sin(beat)),
          -0.5f + 0.3f * std::sin(beat), -0.2f);
    // It rubs them against each other in front of its nose
    const float rub = time_ * 12.0f + phase;
    blend(washing,
          glm::vec3(0.022f + 0.012f * std::cos(rub), shoulder.y - 0.2f,
                    shoulder.z + 0.045f + 0.022f * std::sin(rub)),
          -0.3f, 0.5f);
    const float round = time_ * 3.4f;
    blend(
        rubbing,
        glm::vec3(0.075f + 0.035f * std::sin(round + phase),
                  skeleton.chest.y - 0.175f * (1.0f + 0.75f * (girth_ - 1.0f)),
                  0.0f + 0.04f * std::cos(round + phase)),
        -0.2f, 0.9f);
    // Both paws up in the air, from side to side
    const float swing = time_ * 9.0f + phase;
    const glm::vec3 high =
        shoulder + glm::vec3(0.1f + 0.055f * std::sin(swing), -0.07f, 0.21f);
    blend(waving, high, 0.1f, -0.25f * std::sin(swing));
    if (side == 1) {
      blend(greeting, high, 0.1f, -0.3f * std::sin(swing));
    }
    const float apart = std::abs(std::sin(time_ * 8.5f));
    blend(
        clapping,
        glm::vec3(0.022f + 0.1f * apart, shoulder.y - 0.2f, shoulder.z + 0.1f),
        0.1f, 0.25f - 0.3f * apart);
    const float punch = 0.5f + 0.5f * std::sin(time_ * 8.0f + phase);
    blend(punching,
          shoulder +
              glm::vec3(0.02f, -0.12f + 0.03f * punch, 0.02f + 0.24f * punch),
          -0.1f, 0.0f);
    // Both paws against the whale, it puts its weight into it
    const float shove = 0.5f + 0.5f * std::sin(time_ * 5.0f + 0.6f * phase);
    blend(push_blend_,
          shoulder + glm::vec3(0.015f, -0.19f - 0.03f * shove, 0.1f), 0.5f,
          0.0f);
    blend(jump, shoulder + glm::vec3(0.07f, -0.05f, 0.25f), 0.25f, -0.2f);
    // Stretched to the sides when it yawns
    blend(0.8f * yawn, shoulder + glm::vec3(0.13f, -0.14f, 0.08f), -0.3f,
          -0.5f);
    arm.free = upright;
    arm.reach = reach * glm::vec3(sign, 1.0f, 1.0f);
    arm.reach_pitch = pitch;
    arm.reach_turn = turn;

    // The hind feet stand in front of the hips when it is upright; in the air
    // they come up a bit later than the body
    QuadrupedPose::Leg& hind = pose.legs[2 + side];
    glm::quat level = glm::angleAxis(yaw_, kUp);
    glm::vec3 offset = hind.foot - position_;
    hind.foot = position_ + pose.rotation * (glm::inverse(level) * offset) +
                kUp * (0.9f * lift) +
                pose.rotation *
                    glm::vec3(sign * (0.012f + 0.03f * sitting),
                              0.02f * std::max(0.0f, sign * dance),
                              kFeetForward + 0.03f * sitting) *
                    (upright * kScale);
    hind.toes_down = std::max(hind.toes_down, std::min(1.2f * lift, 0.7f));
  }
  return SolveQuadruped(skeleton, pose);
}

RaccoonFans::RaccoonFans(const Raccoon::Ground& ground, Finder finder,
                         std::uint32_t seed)
    : finder_(std::move(finder)), seed_(seed) {
  for (std::size_t i = 0; i < kCount; ++i) {
    raccoons_.emplace_back(ground, seed + 31u * static_cast<std::uint32_t>(i));
  }
  Reset();
}

void RaccoonFans::Reset() {
  random_.seed(seed_);
  for (Raccoon& raccoon : raccoons_) {
    raccoon.Reset();
  }
  next_arrival_ = 1.0f;
}

int RaccoonFans::GetWatchingCount() const {
  int count = 0;
  for (const Raccoon& raccoon : raccoons_) {
    count += raccoon.GetActivity() == Raccoon::Activity::kComing ||
                     raccoon.GetActivity() == Raccoon::Activity::kCheering
                 ? 1
                 : 0;
  }
  return count;
}

void RaccoonFans::Update(float time_delta, bool cheering, glm::vec3 bear,
                         glm::vec3 bear_head, glm::vec3 heading) {
  if (time_delta <= 0.0f) {
    return;
  }
  for (Raccoon& raccoon : raccoons_) {
    raccoon.Update(time_delta, bear_head);
    glm::vec3 offset = raccoon.GetPosition() - bear;
    bool past = glm::length(glm::vec2(offset.x, offset.z)) > kGoneDistance;
    bool tired = (raccoon.GetActivity() == Raccoon::Activity::kCheering &&
                  raccoon.GetActivityTime() > kWatchTime) ||
                 (raccoon.GetActivity() == Raccoon::Activity::kComing &&
                  raccoon.GetActivityTime() > 2.0f * kWatchTime);
    if (!cheering || past || tired) {
      raccoon.Leave();
    }
  }
  if (!cheering) {
    next_arrival_ = std::min(next_arrival_, 1.0f);
    return;
  }

  // Another one comes out of the woods every few seconds, not too close to the
  // others
  next_arrival_ -= time_delta;
  if (next_arrival_ > 0.0f || GetWatchingCount() >= kMaxWatching) {
    return;
  }
  next_arrival_ = 0.4f;  // tries again soon if there is no spot
  auto hidden = std::ranges::find_if(
      raccoons_, [](const Raccoon& raccoon) { return !raccoon.IsVisible(); });
  glm::vec2 from, spot;
  if (hidden == raccoons_.end() ||
      !finder_(bear, heading, random_, from, spot)) {
    return;
  }
  for (const Raccoon& other : raccoons_) {
    glm::vec3 there = other.GetPosition();
    if (other.IsVisible() &&
        glm::distance(glm::vec2(there.x, there.z), spot) < kSpacing) {
      return;
    }
  }
  hidden->ComeAndCheer(from, spot);
  std::uniform_real_distribution<float> wait(2.5f, 5.0f);
  next_arrival_ = wait(random_);
}

void RaccoonFans::Celebrate() {
  for (Raccoon& raccoon : raccoons_) {
    if (raccoon.GetActivity() == Raccoon::Activity::kCheering) {
      raccoon.Cheer();
    }
  }
}

int RaccoonFans::TakeChatters() {
  int result = 0;
  for (Raccoon& raccoon : raccoons_) {
    result += raccoon.TakeChatters();
  }
  return result;
}

}  // namespace bibo::scene
