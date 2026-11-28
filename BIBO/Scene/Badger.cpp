#include "Badger.hpp"

#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "BadgerModel.hpp"

namespace bibo::scene {

namespace {
const float kPi = glm::pi<float>();
const glm::vec3 kUp(0.0f, 1.0f, 0.0f);
const glm::vec3 kLeft(1.0f, 0.0f, 0.0f);
const glm::vec3 kForward(0.0f, 0.0f, 1.0f);

float Approach(float value, float target, float half_life, float time_delta) {
  return value + (target - value) * (1.0f - std::exp2(-time_delta / half_life));
}

glm::mat4 RotationX(float angle) {
  return glm::rotate(glm::mat4(1.0f), angle, kLeft);
}

glm::mat4 RotationY(float angle) {
  return glm::rotate(glm::mat4(1.0f), angle, kUp);
}

glm::mat4 Translation(glm::vec3 offset) {
  return glm::translate(glm::mat4(1.0f), offset);
}
}  // namespace

Roamer::Habits Badger::MakeHabits() {
  Habits habits;
  habits.walk_speed = 1.3f;
  habits.flee_speed = 3.4f;
  habits.home_radius = 9.0f;
  habits.wary_distance = 12.0f;
  habits.shy_distance = 5.0f;
  habits.safe_distance = 11.0f;
  habits.stride_length = 0.4f * kScale;
  habits.turn_rate = 2.6f;
  habits.rest_min = 3.0f;
  habits.rest_max = 8.0f;
  habits.max_slope = 0.8f;
  habits.head_height = 0.2f * kScale;
  return habits;
}

Badger::Badger(Ground ground, Path path)
    : Roamer(MakeHabits(), std::move(ground), std::move(path)) {}

void Badger::Animate(float time_delta) {
  dig_ = Approach(dig_, IsDigging() ? 1.0f : 0.0f, 0.2f, time_delta);
}

glm::vec3 Badger::GetColliderCenter() const {
  return GetPosition() + kUp * (0.2f * kScale);
}

float Badger::GetColliderRadius() const { return 0.19f * kScale; }

std::vector<glm::mat4> Badger::GetPose() const {
  std::vector<glm::mat4> parts(BadgerModel::kPartCount);
  const glm::mat4 scale = glm::scale(glm::mat4(1.0f), glm::vec3(kScale));
  const float cycle = GetGaitCycle();
  const float stride = GetStride(), run = GetRun(), time = GetTime();
  const float alert = GetAlert();

  // It waddles: the body rolls from side to side and bobs with every step, the
  // nose goes down while it digs
  float bob = stride * (0.01f + 0.012f * run) * std::abs(std::sin(cycle));
  float roll = stride * (0.07f + 0.03f * run) * std::sin(cycle);
  float breathing = 0.006f * std::sin(time * 2.1f);
  float pitch = 0.1f * dig_ + breathing;
  glm::mat4 frame = Translation(GetPosition()) * RotationY(GetYaw());
  glm::mat4 body =
      frame * Translation(kUp * (bob * kScale)) *
      glm::rotate(glm::mat4(1.0f), roll, kForward) *
      Translation(glm::vec3(0.0f, kBadgerHeight * 0.5f, 0.0f) * kScale) *
      RotationX(pitch) *
      Translation(glm::vec3(0.0f, -kBadgerHeight * 0.5f, 0.0f) * kScale);
  parts[BadgerModel::kBody] = body * scale;

  // The head: low while it walks (it follows its nose), down in the hole while
  // it digs (sniffing in bursts), up and towards the bear while it watches
  float sniff =
      0.05f * std::sin(time * 12.0f) * std::max(0.0f, std::sin(time * 1.1f));
  float down = (1.0f - alert) * (0.22f + 0.3f * dig_ + sniff) - 0.2f * alert;
  parts[BadgerModel::kHead] =
      body * Translation(kBadgerNeck * kScale) *
      RotationY(GetHeadYaw() + stride * 0.08f * std::sin(cycle)) *
      RotationX(down - GetHeadPitch()) * scale;

  parts[BadgerModel::kTail] =
      body * Translation(kBadgerTail * kScale) *
      RotationY(0.25f * std::sin(time * 2.6f) * (0.3f + stride)) *
      RotationX(0.35f - 0.25f * run) * scale;

  for (int side = 0; side < 2; ++side) {
    float sign = side == 0 ? 1.0f : -1.0f;
    // Trot: diagonal pairs of legs step together
    float amplitude = 0.42f + 0.2f * run;
    float front_swing =
        stride * amplitude * std::sin(cycle + (side == 0 ? 0.0f : kPi));
    float hind_swing =
        stride * amplitude * std::sin(cycle + (side == 0 ? kPi : 0.0f));
    // Digging: the front paws scratch the ground in turns
    float scratch =
        dig_ * (1.0f - stride) *
        (0.25f + 0.45f * std::sin(time * 9.0f + (side == 0 ? 0.0f : kPi)));
    parts[side == 0 ? BadgerModel::kFrontLeft : BadgerModel::kFrontRight] =
        body *
        Translation(kBadgerShoulder * glm::vec3(sign, 1.0f, 1.0f) * kScale) *
        RotationX(front_swing - scratch - pitch) * scale;
    parts[side == 0 ? BadgerModel::kHindLeft : BadgerModel::kHindRight] =
        frame *
        Translation((kBadgerHip * glm::vec3(sign, 1.0f, 1.0f) + kUp * bob) *
                    kScale) *
        RotationX(hind_swing) * scale;
  }
  return parts;
}

}  // namespace bibo::scene
