#include "Squirrel.hpp"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

#include "SquirrelModel.hpp"

namespace bibo::scene {

namespace {
const glm::vec3 kUp(0.0f, 1.0f, 0.0f);
const glm::vec3 kLeft(1.0f, 0.0f, 0.0f);
// Upright it leans back this far (radians), its hips are this much lower then
// (model units), the hind legs are folded forward under it
const float kRearAngle = 1.15f, kHipDrop = 0.04f, kLegFold = 0.9f;
// How high it hops with every bound (model units): walking, running
const float kHopHeight = 0.035f, kBoundHeight = 0.08f;

float Smooth(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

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

Roamer::Habits Squirrel::MakeHabits() {
  Habits habits;
  habits.walk_speed = 2.2f;
  habits.flee_speed = 7.5f;
  habits.home_radius = 7.0f;
  habits.wary_distance = 16.0f;
  habits.shy_distance = 6.0f;
  habits.safe_distance = 13.0f;
  habits.stride_length = 0.45f * kScale;
  habits.turn_rate = 7.0f;
  habits.rest_min = 2.0f;
  habits.rest_max = 6.0f;
  habits.max_slope = 1.2f;
  habits.head_height = 0.3f * kScale;
  return habits;
}

Squirrel::Squirrel(Ground ground, Path path)
    : Roamer(MakeHabits(), std::move(ground), std::move(path)) {}

bool Squirrel::IsNibbling() const {
  // At every other spot (at the others it searches the ground)
  return GetActivity() == Activity::kResting && GetRestCount() % 2 == 0;
}

void Squirrel::Animate(float time_delta) {
  bool watching = GetActivity() == Activity::kWatching;
  upright_ = Approach(upright_, IsNibbling() || watching ? 1.0f : 0.0f, 0.1f,
                      time_delta);
  nibble_ = Approach(nibble_, IsNibbling() ? 1.0f : 0.0f, 0.15f, time_delta);
}

glm::vec3 Squirrel::GetColliderCenter() const {
  return GetPosition() + kUp * (0.14f * kScale);
}

float Squirrel::GetColliderRadius() const { return 0.13f * kScale; }

std::vector<glm::mat4> Squirrel::GetPose() const {
  std::vector<glm::mat4> parts(SquirrelModel::kPartCount);
  const glm::mat4 scale = glm::scale(glm::mat4(1.0f), glm::vec3(kScale));
  const float upright = Smooth(upright_);
  const float cycle = GetGaitCycle();
  const float stride = GetStride(), run = GetRun(), time = GetTime();

  // It bounds: one hop per stride, stretched out in the air
  float hop = stride * glm::mix(kHopHeight, kBoundHeight, run) *
              std::max(0.0f, std::sin(cycle));
  float breathing = 0.02f * std::sin(time * 5.0f);
  float lean = kRearAngle * upright + breathing * (0.3f + upright) -
               stride * 0.22f * std::cos(cycle);

  glm::mat4 frame =
      Translation(GetPosition() + kUp * (hop * kScale)) * RotationY(GetYaw());
  // The body turns up around the hips, which come down when it sits
  glm::mat4 body =
      frame *
      Translation((kSquirrelHips - kUp * (kHipDrop * upright)) * kScale) *
      RotationX(-lean) * Translation(-kSquirrelHips * kScale);
  parts[SquirrelModel::kBody] = body * scale;

  // The head stays about level, looks at the bear, bobs while it nibbles and
  // goes down to the ground while it searches
  bool searching = GetActivity() == Activity::kResting && !IsNibbling();
  float search = searching ? 0.45f + 0.12f * std::sin(time * 7.0f) : 0.0f;
  float chew = nibble_ * 0.07f * std::sin(time * 19.0f);
  parts[SquirrelModel::kHead] =
      body * Translation(kSquirrelNeck * kScale) * RotationX(0.8f * lean) *
      RotationY(GetHeadYaw()) *
      RotationX(-GetHeadPitch() + chew + (1.0f - upright) * search +
                0.25f * nibble_) *
      scale;

  // The tail stands up behind it (also when it sits up), streams behind it when
  // it runs and flicks when it watches the bear
  float flick = GetAlert() * 0.3f * std::sin(time * 11.0f) *
                std::max(0.0f, std::sin(time * 2.3f));
  parts[SquirrelModel::kTail] =
      body * Translation(kSquirrelTail * kScale) *
      RotationX(0.85f * lean - 1.25f * std::max(run, 0.35f * stride) + flick +
                0.06f * std::sin(time * 1.7f)) *
      scale;

  for (int side = 0; side < 2; ++side) {
    float sign = side == 0 ? 1.0f : -1.0f;
    // Bounding: the front legs reach forward together, then the hind legs
    float front_swing = stride * 0.75f * std::sin(cycle + 0.25f * sign);
    float hind_swing = stride * 0.85f * std::sin(cycle + 2.6f + 0.25f * sign);
    // The paws hang in front of the chest when it is upright, at its mouth when
    // it nibbles (they turn what it holds)
    float raise =
        upright * 0.35f +
        nibble_ * (0.85f + 0.08f * std::sin(time * 6.0f + 1.5f * sign));
    parts[side == 0 ? SquirrelModel::kFrontLeft : SquirrelModel::kFrontRight] =
        body *
        Translation(kSquirrelShoulder * glm::vec3(sign, 1.0f, 1.0f) * kScale) *
        glm::rotate(glm::mat4(1.0f), -sign * 0.3f * nibble_,
                    glm::vec3(0.0f, 0.0f, 1.0f)) *
        RotationX(front_swing + lean * 0.6f * upright - raise) * scale;

    // Hind legs: under the hips, turned with the body (not leaned with it),
    // folded forward when it sits
    glm::vec3 hip = (kSquirrelHip * glm::vec3(sign, 1.0f, 1.0f) -
                     kUp * (kHipDrop * upright)) *
                    kScale;
    parts[side == 0 ? SquirrelModel::kHindLeft : SquirrelModel::kHindRight] =
        frame * Translation(hip) * RotationX(hind_swing - kLegFold * upright) *
        scale;
  }
  return parts;
}

}  // namespace bibo::scene
