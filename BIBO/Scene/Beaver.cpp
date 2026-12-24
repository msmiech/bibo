#include "Beaver.hpp"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

#include "../Util/Math.hpp"
#include "../World/Noise.hpp"
#include "BeaverModel.hpp"
#include "IdleMotion.hpp"
#include "Limb.hpp"

namespace bibo::scene {

using math::Approach;
using math::Envelope;
using math::kForward;
using math::kPi;
using math::kUp;
using math::RotationX;
using math::Smooth;
using math::Translation;
using math::Uniform;
using math::WrapAngle;

namespace {
const float kTurnRate = 2.5f;  // radians per second
// the mouth opens and closes once per sound
const float kSoundDuration = 0.17f;
const float kNibbleDuration = 2.4f;
const float kCheerDuration = 1.0f;
const float kSlapDuration = 0.7f;
const float kWaveDuration = 1.6f;
const float kScratchDuration = 1.8f;
// It changes its gesture this often while it talks (seconds)
const float kGestureTime = 1.7f;
// Height of the marker above the head (world units)
const float kMarkerHeight = 0.6f;
}  // namespace

Beaver::Beaver(glm::vec3 position, glm::vec3 direction, std::uint32_t seed)
    : home_(position),
      home_direction_(
          glm::length(glm::vec3(direction.x, 0.0f, direction.z)) > 1e-6f
              ? glm::normalize(glm::vec3(direction.x, 0.0f, direction.z))
              : kForward),
      seed_(seed) {
  Reset();
}

void Beaver::Reset() {
  random_.seed(seed_);
  position_ = home_;
  yaw_ = std::atan2(home_direction_.x, home_direction_.z);
  head_yaw_ = head_pitch_ = eye_yaw_ = eye_pitch_ = 0.0f;
  time_ = 0.0f;
  talking_ = false;
  talk_blend_ = mouth_ = nod_ = 0.0f;
  mouth_time_ = nibble_time_ = scratch_time_ = cheer_time_ = slap_time_ =
      wave_time_ = -1.0f;
  nibbles_ = 0;
  attentive_ = false;
  next_nibble_ = Uniform(random_, 2.0f, 5.0f);
  next_slap_ = Uniform(random_, 7.0f, 12.0f);
}

void Beaver::SetTalking(bool talking) {
  this->talking_ = talking;
  if (talking) {
    nibble_time_ = scratch_time_ = -1.0f;
  }
}

void Beaver::Speak() { mouth_time_ = 0.0f; }

void Beaver::Cheer() {
  cheer_time_ = 0.0f;
  slap_time_ = 0.25f;  // the tail slaps when it lands
  nibble_time_ = scratch_time_ = -1.0f;
}

void Beaver::Update(float time_delta, glm::vec3 bear) {
  if (time_delta <= 0.0f) {
    return;
  }
  time_ += time_delta;

  // Turns to the bear when it is close and looks at it, otherwise it looks
  // along the track and around a bit
  glm::vec3 to_bear = bear - position_;
  float horizontal = glm::length(glm::vec2(to_bear.x, to_bear.z));
  bool noticed = horizontal < kAttentionDistance && horizontal > 0.1f;
  // Waves when the bear comes (not when it was just here)
  if (noticed && !attentive_ && !talking_ && cheer_time_ < 0.0f) {
    wave_time_ = 0.0f;
    nibble_time_ = scratch_time_ = -1.0f;
  }
  attentive_ = noticed;
  float wanted_yaw = attentive_
                         ? std::atan2(to_bear.x, to_bear.z)
                         : std::atan2(home_direction_.x, home_direction_.z);
  float turn = WrapAngle(wanted_yaw - yaw_);
  yaw_ = WrapAngle(
      yaw_ + std::clamp(turn, -kTurnRate * time_delta, kTurnRate * time_delta));
  float look_yaw, look_pitch;
  if (attentive_) {
    glm::vec3 from_head = bear - GetFacePosition();
    look_yaw = WrapAngle(std::atan2(from_head.x, from_head.z) - yaw_);
    look_pitch = std::atan2(from_head.y,
                            glm::length(glm::vec2(from_head.x, from_head.z)));
  } else {
    look_yaw = 0.5f * std::sin(time_ * 0.37f) * std::sin(time_ * 0.11f + 1.0f);
    look_pitch = 0.1f * std::sin(time_ * 0.23f);
  }
  head_yaw_ =
      Approach(head_yaw_, std::clamp(look_yaw, -0.9f, 0.9f), 0.15f, time_delta);
  head_pitch_ = Approach(head_pitch_, std::clamp(look_pitch, -0.5f, 0.4f),
                         0.15f, time_delta);
  // The eyes are quicker than the head: they look there first and take the rest
  // of the turn the head cannot make
  eye_yaw_ = Approach(eye_yaw_, std::clamp(look_yaw - head_yaw_, -0.4f, 0.4f),
                      0.03f, time_delta);
  eye_pitch_ =
      Approach(eye_pitch_, std::clamp(look_pitch - head_pitch_, -0.3f, 0.3f),
               0.03f, time_delta);
  talk_blend_ = Approach(talk_blend_, talking_ ? 1.0f : 0.0f, 0.2f, time_delta);

  // The mouth opens and closes once per sound, the head nods with it
  if (mouth_time_ >= 0.0f) {
    mouth_time_ += time_delta;
    if (mouth_time_ > kSoundDuration) {
      mouth_time_ = -1.0f;
    }
  }
  float sound =
      mouth_time_ >= 0.0f ? std::sin(kPi * mouth_time_ / kSoundDuration) : 0.0f;
  nod_ = 0.07f * sound;

  // Between the conversations: gnawing at a stick (quick small bites), and
  // slapping the tail
  if (nibble_time_ >= 0.0f) {
    nibble_time_ += time_delta;
    if (nibble_time_ > kNibbleDuration) {
      nibble_time_ = -1.0f;
    }
  } else if (!talking_ && cheer_time_ < 0.0f && wave_time_ < 0.0f &&
             scratch_time_ < 0.0f) {
    next_nibble_ -= time_delta;
    if (next_nibble_ <= 0.0f) {
      // (every third time it scratches itself instead)
      (++nibbles_ % 3 == 0 ? scratch_time_ : nibble_time_) = 0.0f;
      next_nibble_ = Uniform(random_, 4.0f, 9.0f);
    }
  }
  if (scratch_time_ >= 0.0f) {
    scratch_time_ += time_delta;
    if (scratch_time_ > kScratchDuration) {
      scratch_time_ = -1.0f;
    }
  }
  float nibble = Envelope(nibble_time_, kNibbleDuration, 0.35f);
  mouth_ = std::max(sound, nibble * 0.35f * std::abs(std::sin(time_ * 19.0f)));

  if (wave_time_ >= 0.0f) {
    wave_time_ += time_delta;
    if (wave_time_ > kWaveDuration || talking_) {
      wave_time_ = -1.0f;
    }
  }
  if (cheer_time_ >= 0.0f) {
    cheer_time_ += time_delta;
    if (cheer_time_ > kCheerDuration) {
      cheer_time_ = -1.0f;
    }
  }
  if (slap_time_ >= 0.0f) {
    slap_time_ += time_delta;
    if (slap_time_ > kSlapDuration) {
      slap_time_ = -1.0f;
    }
  } else if (!talking_) {
    next_slap_ -= time_delta;
    if (next_slap_ <= 0.0f) {
      slap_time_ = 0.0f;
      next_slap_ = Uniform(random_, 9.0f, 16.0f);
    }
  }
}

glm::vec3 Beaver::GetMarkerPosition() const {
  return position_ + kUp * (kBeaverHeight * kScale + kMarkerHeight +
                            0.07f * std::sin(time_ * 2.2f));
}

glm::quat Beaver::GetMarkerRotation() const {
  return glm::angleAxis(time_ * 1.3f, kUp);
}

glm::vec3 Beaver::GetColliderCenter() const {
  return position_ + kUp * (0.42f * kScale);
}

float Beaver::GetColliderRadius() const { return 0.42f * kScale; }

glm::vec3 Beaver::GetFacePosition() const {
  std::vector<glm::mat4> pose = GetPose();
  return 0.5f * (glm::vec3(pose[BeaverModel::kEyeLeft][3]) +
                 glm::vec3(pose[BeaverModel::kEyeRight][3]));
}

glm::vec3 Beaver::GetHeadPosition() const {
  glm::quat turn = glm::angleAxis(yaw_, kUp);
  return position_ +
         turn * ((kBeaverNeck + glm::vec3(0.0f, 0.12f, 0.1f)) * kScale);
}

Beaver::Hand Beaver::Gesture(int side) const {
  // One gesture after the other, with a smooth change between them
  const float beat = std::sin(time_ * 5.2f + 1.9f * static_cast<float>(side));
  auto gesture = [&](int turn) -> Hand {
    switch (world::noise::Hash(turn, side == 0 ? 3 : 4, seed_) % 4u) {
      case 0:  // the open hand to the side
        return {glm::vec3(0.27f, 0.52f + 0.02f * beat, 0.19f), 0.25f, -0.7f};
      case 1:  // it shows the way
        return {glm::vec3(0.2f, 0.6f + 0.03f * beat, 0.31f), 0.15f, -0.1f};
      case 2:  // on its heart
        return {glm::vec3(0.07f, 0.53f + 0.012f * beat, 0.27f), 0.5f, 1.3f};
      default:  // it counts the reasons
        return {glm::vec3(0.15f, 0.55f + 0.035f * beat, 0.27f), 0.9f, 0.2f};
    }
  };
  // (the hands do not change at the same moment)
  const float t = time_ / kGestureTime + 0.4f * static_cast<float>(side);
  const int turn = static_cast<int>(std::floor(t));
  const float change = Smooth((t - std::floor(t)) / 0.3f);
  Hand from = gesture(turn - 1), to = gesture(turn);
  return {glm::mix(from.position, to.position, change),
          glm::mix(from.pitch, to.pitch, change),
          glm::mix(from.turn, to.turn, change)};
}

Beaver::Hand Beaver::GetHand(int side) const {
  // The hands lie on the belly
  Hand hand{glm::vec3(0.165f, 0.425f + 0.004f * std::sin(time_ * 2.1f), 0.275f),
            -0.45f, 0.75f};
  auto blend = [&hand](float weight, const Hand& to) {
    hand.position = glm::mix(hand.position, to.position, weight);
    hand.pitch = glm::mix(hand.pitch, to.pitch, weight);
    hand.turn = glm::mix(hand.turn, to.turn, weight);
  };
  blend(talk_blend_, Gesture(side));
  // They hold the stick in front of the teeth
  const float bite = std::sin(time_ * 19.0f);
  blend(Envelope(nibble_time_, kNibbleDuration, 0.35f),
        {glm::vec3(0.085f, 0.655f + 0.004f * bite, 0.255f), 0.7f, 0.25f});
  blend(Envelope(cheer_time_, kCheerDuration, 0.15f),
        {glm::vec3(0.27f + 0.02f * bite, 0.81f, 0.13f), 1.2f, -0.3f});
  if (side == 1) {
    // It waves with its right hand, and scratches behind its ear
    const float swing = std::sin(std::max(wave_time_, 0.0f) * 11.0f);
    blend(Envelope(wave_time_, kWaveDuration, 0.25f),
          {glm::vec3(0.25f + 0.06f * swing, 0.82f, 0.15f), 1.35f,
           -0.35f * swing});
    const float rub = std::sin(time_ * 24.0f);
    blend(Envelope(scratch_time_, kScratchDuration, 0.3f),
          {glm::vec3(0.185f, 0.835f + 0.014f * rub, 0.07f), 0.9f, 0.9f});
  }
  return hand;
}

std::vector<glm::mat4> Beaver::GetPose() const {
  using Model = BeaverModel;
  const auto& joints = Model::Joints();
  std::vector<glm::mat4> parts(Model::kPartCount);
  const glm::mat4 scale = glm::scale(glm::mat4(1.0f), glm::vec3(kScale));
  auto turned = [](float angle, glm::vec3 axis) {
    return glm::rotate(glm::mat4(1.0f), angle, axis);
  };

  // Cheering: it crouches, hops with the arms up and lands softly
  float hop = 0.0f, hop_pitch = 0.0f;
  if (cheer_time_ >= 0.0f && cheer_time_ < 0.45f) {
    float t = cheer_time_ / 0.45f;
    hop = 4.0f * 0.12f * t * (1.0f - t) * kScale;
    hop_pitch = -0.12f * std::sin(kPi * t);
  }
  const float landing = Envelope(cheer_time_ - 0.45f, 0.3f, 0.12f);
  const float breathing = 0.012f * std::sin(time_ * 2.1f);
  const float nibble = Envelope(nibble_time_, kNibbleDuration, 0.35f);
  const float scratch = Envelope(scratch_time_, kScratchDuration, 0.3f);
  const float wave = Envelope(wave_time_, kWaveDuration, 0.25f);
  // Leans towards the bear while talking and over its hands while nibbling. The
  // upper body does more of it than the seat, and sways a bit.
  const float pitch = 0.02f * talk_blend_ + 0.4f * hop_pitch;
  const float bend = 0.05f * talk_blend_ * (1.0f + std::sin(time_ * 1.9f)) +
                     0.13f * nibble + hop_pitch + 0.1f * landing +
                     0.015f * std::sin(time_ * 1.3f) - 0.05f * wave;
  const float sway = 0.05f * talk_blend_ * std::sin(time_ * 1.6f) +
                     0.02f * idle::Wander(0.7f * time_, seed_) + 0.07f * wave +
                     0.1f * scratch;
  const float squash = 1.0f + breathing - 0.05f * landing;

  glm::mat4 frame =
      Translation(position_ + kUp * hop) * turned(yaw_, kUp) * RotationX(pitch);
  parts[Model::kBody] =
      frame * scale *
      glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, squash, 1.0f));
  glm::mat4 chest =
      frame *
      Translation(kBeaverChest * kScale * glm::vec3(1.0f, squash, 1.0f)) *
      turned(sway, kForward) *
      turned(0.35f * head_yaw_ + 0.05f * talk_blend_ * std::sin(time_ * 1.1f),
             kUp) *
      RotationX(bend);
  parts[Model::kChest] =
      chest * scale *
      glm::scale(glm::mat4(1.0f), glm::vec3(1.0f + 1.5f * breathing, 1.0f,
                                            1.0f + 2.0f * breathing));

  // The head: level whatever the body does
  glm::vec3 neck =
      glm::vec3(chest * glm::vec4((kBeaverNeck - kBeaverChest) * kScale, 1.0f));
  glm::mat4 head = Translation(neck) * turned(yaw_ + head_yaw_, kUp) *
                   RotationX(-head_pitch_ + nod_ + 0.14f * nibble +
                             0.03f * nibble * std::sin(time_ * 19.0f)) *
                   turned(0.08f * talk_blend_ * std::sin(time_ * 1.7f) +
                              0.25f * scratch - 0.12f * wave + 0.4f * sway,
                          kForward);
  parts[Model::kHead] = head * scale;
  parts[Model::kJaw] = head * Translation(kBeaverJaw * kScale) *
                       RotationX(0.5f * mouth_) * scale;
  // The eyes turn in their sockets (yaw left, pitch up) and blink, they are
  // half closed when it scratches itself
  const float closed = std::max(idle::Blink(time_, seed_), 0.7f * scratch);
  for (int side = 0; side < 2; ++side) {
    const float sign = side == 0 ? 1.0f : -1.0f;
    parts[Model::kEyeLeft + side] =
        head * Translation(Model::EyeCenter(side == 0) * kScale) *
        turned(eye_yaw_, kUp) * RotationX(-eye_pitch_) * scale *
        glm::scale(glm::mat4(1.0f),
                   glm::vec3(1.0f, 1.0f - 0.92f * closed, 1.0f));
    const float twitch = idle::Pulse(
        time_, 3.1f, 0.2f, seed_ + 41u + static_cast<std::uint32_t>(side));
    parts[Model::kEarLeft + side] =
        head *
        Translation((joints[Model::kEarLeft + side] - kBeaverNeck) * kScale) *
        turned(-0.45f * sign * twitch, kForward) * RotationX(-0.4f * twitch) *
        scale;

    // The arms: the hands go somewhere, the elbows point back and out
    const glm::vec3 mirror(sign, 1.0f, 1.0f);
    const Hand hand = GetHand(side);
    auto on_chest = [&](glm::vec3 point) {
      return glm::vec3(chest *
                       glm::vec4((point - kBeaverChest) * kScale, 1.0f));
    };
    const glm::mat3 chest_turn(chest);
    const glm::vec3 pole = glm::vec3(0.9f, -0.5f, -0.6f) * mirror;
    LimbPose arm = SolveLimb(
        {joints[Model::kArmLeft + side], joints[Model::kForearmLeft + side],
         joints[Model::kHandLeft + side], pole},
        kScale, on_chest(kBeaverShoulder * mirror),
        on_chest(hand.position * mirror), chest_turn * pole);
    auto place = [&](glm::vec3 position, const glm::mat3& rotation) {
      return Translation(position) * glm::mat4(rotation) * scale;
    };
    parts[Model::kArmLeft + side] =
        place(on_chest(kBeaverShoulder * mirror), arm.upper);
    parts[Model::kForearmLeft + side] = place(arm.middle, arm.lower);
    parts[Model::kHandLeft + side] =
        place(arm.end, chest_turn * glm::mat3(turned(-sign * hand.turn, kUp) *
                                              RotationX(-hand.pitch)));
  }

  // The stick between its hands: it turns it and pushes it on while it gnaws
  // (hidden in the body when it has none)
  const float held = Smooth((nibble - 0.5f) / 0.4f);
  glm::vec3 between =
      0.5f *
      glm::vec3(
          parts[Model::kHandLeft] * glm::vec4(0.0f, 0.012f, 0.045f, 1.0f) +
          parts[Model::kHandRight] * glm::vec4(0.0f, 0.012f, 0.045f, 1.0f));
  glm::mat4 across = turned(yaw_ + 0.35f * head_yaw_, kUp);
  between +=
      glm::vec3(across * glm::vec4(0.05f * std::sin(time_ * 1.5f) * kScale,
                                   0.0f, 0.0f, 0.0f));
  parts[Model::kStick] =
      held > 0.01f ? Translation(between) * across *
                         RotationX(1.2f * std::sin(time_ * 2.0f)) * scale *
                         glm::scale(glm::mat4(1.0f), glm::vec3(held))
                   : parts[Model::kBody] * Translation(kBeaverChest) *
                         glm::scale(glm::mat4(1.0f), glm::vec3(0.01f));

  // The feet stay on the ground (only turned with the body), they point a bit
  // outwards; it taps with one of them while it talks
  glm::mat4 turn = turned(yaw_, kUp);
  for (int side = 0; side < 2; ++side) {
    float sign = side == 0 ? 1.0f : -1.0f;
    glm::vec3 foot = glm::vec3(
        turn *
        glm::vec4(kBeaverFoot * glm::vec3(sign, 1.0f, 1.0f) * kScale, 0.0f));
    float tap = side == 0 ? 0.13f * talk_blend_ *
                                std::max(0.0f, std::sin(time_ * 7.0f)) *
                                std::max(0.0f, std::sin(time_ * 0.8f))
                          : 0.0f;
    parts[side == 0 ? Model::kFootLeft : Model::kFootRight] =
        Translation(position_ + foot + kUp * hop) * turn *
        turned(0.3f * sign, kUp) * RotationX(std::min(0.6f, 0.9f * hop) - tap) *
        scale;
  }

  // The tail lies on the ground and sways a little, it is lifted and slapped
  // down (the body leaning forward lifts it). Its end lags behind.
  auto slap = [this](float t) {
    if (slap_time_ < 0.0f || t < 0.0f) {
      return 0.0f;
    }
    return t < 0.35f ? 0.7f * Smooth(t / 0.35f)
                     : 0.7f * (1.0f - Smooth((t - 0.35f) / 0.08f)) +
                           0.08f * std::sin(kPi * std::clamp((t - 0.43f) / 0.2f,
                                                             0.0f, 1.0f));
  };
  const float lift = slap(slap_time_);
  glm::mat4 tail = frame * Translation(kBeaverTail * kScale) *
                   turned(0.12f * std::sin(time_ * 0.9f), kUp) *
                   RotationX(lift - pitch);
  parts[Model::kTail] = tail * scale;
  parts[Model::kTailTip] =
      tail * Translation((joints[Model::kTailTip] - kBeaverTail) * kScale) *
      turned(0.1f * std::sin(time_ * 0.9f - 0.8f), kUp) *
      RotationX(0.7f * (slap(slap_time_ - 0.07f) - lift) +
                0.05f * std::max(0.0f, std::sin(time_ * 1.7f))) *
      scale;
  return parts;
}

}  // namespace bibo::scene
