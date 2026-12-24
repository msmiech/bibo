#include "Squirrel.hpp"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

#include "../Util/Math.hpp"
#include "SquirrelModel.hpp"

namespace bibo::scene {

using math::Approach;
using math::kPi;
using math::kTau;
using math::kUp;
using math::Smooth;

namespace {
// Upright it leans back this far (radians), its hips are this much lower then
// (model units), the hind feet stand this far in front of the hips
const float kRearAngle = 1.08f, kHipDrop = 0.075f, kFeetForward = 0.07f;
// How high it hops with every bound (model units): walking, running
const float kHopHeight = 0.035f, kBoundHeight = 0.085f;
// Both hind feet push off, it lands on the front ones: when in the cycle they
// are put down
const std::array<float, 4> kBound = {0.0f, 0.07f, 0.46f, 0.5f};
// ... and when the hind ones leave the ground: walking, running
const float kStepOff = 0.86f, kPushOff = 0.72f;

std::array<glm::vec3, 4> Feet() {
  std::array<glm::vec3, 4> feet = SquirrelModel::Skeleton().Feet();
  for (glm::vec3& foot : feet) {
    foot *= Squirrel::kScale;
  }
  return feet;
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
  habits.walk = {.offsets = kBound,
                 .duty = 0.4f,
                 .stride = 0.42f * kScale,
                 .lift = 0.035f * kScale};
  habits.run = {.offsets = kBound,
                .duty = 0.27f,
                .stride = 0.85f * kScale,
                .lift = 0.06f * kScale};
  habits.turn_rate = 7.0f;
  habits.rest_min = 2.0f;
  habits.rest_max = 6.0f;
  habits.max_slope = 1.2f;
  habits.head_height = 0.3f * kScale;
  habits.dodge = 0.45f;
  return habits;
}

Squirrel::Squirrel(Ground ground, Path path, Trees trees)
    : Roamer(MakeHabits(), Feet(), std::move(ground), std::move(path),
             std::move(trees)) {}

bool Squirrel::IsNibbling() const {
  // At every other spot (at the others it searches the ground)
  return GetActivity() == Activity::kResting && GetRestCount() % 2 == 0;
}

void Squirrel::Animate(float time_delta) {
  const float time = GetTime(), since = GetActivityTime();
  const bool watching = GetActivity() == Activity::kWatching;
  const bool resting = GetActivity() == Activity::kResting;
  upright_ = Approach(upright_, IsNibbling() || watching ? 1.0f : 0.0f, 0.1f,
                      time_delta);
  // It washes its face first at some spots, then it nibbles: a few bites, a
  // look around, and on
  const bool washing =
      IsNibbling() && GetRestCount() % 4 == 2 && since > 0.4f && since < 2.0f;
  const bool eating = IsNibbling() && !washing && since > 0.3f;
  const bool biting = eating && std::fmod(since, 2.3f) < 1.6f;
  wash_ = Approach(wash_, washing ? 1.0f : 0.0f, 0.08f, time_delta);
  nibble_ = Approach(nibble_, eating ? 1.0f : 0.0f, 0.1f, time_delta);
  bite_ = Approach(bite_, biting ? 1.0f : 0.0f, 0.07f, time_delta);
  // (it drops the nut when it runs, and keeps it while it looks at the bear)
  const bool holds = eating || (watching && nut_ > 0.5f);
  nut_ = Approach(nut_, holds ? 1.0f : 0.0f, 0.04f, time_delta);

  // It searches with its nose, lifts its head in between and scratches
  const bool searching = resting && !IsNibbling();
  const float round = std::fmod(since, 2.6f);
  search_ = Approach(search_, searching && round < 2.0f ? 1.0f : 0.0f, 0.09f,
                     time_delta);
  dig_ = Approach(dig_, searching && round > 0.7f && round < 1.6f ? 1.0f : 0.0f,
                  0.06f, time_delta);

  tail_side_.Update(
      -0.07f * GetTurn() + 0.1f * idle::Wander(0.9f * time, GetSeed()),
      time_delta);
  // Streams behind it when it runs
  tail_lift_.Update(
      -1.05f * std::max(GetRun() * GetStride(), 0.4f * GetStride()) -
          0.35f * GetClimb(),
      time_delta);
}

glm::vec3 Squirrel::GetColliderCenter() const {
  return GetPosition() + kUp * (0.14f * kScale);
}

float Squirrel::GetColliderRadius() const { return 0.13f * kScale; }

std::vector<glm::mat4> Squirrel::GetPose() const {
  const QuadrupedSkeleton& skeleton = SquirrelModel::Skeleton();
  const float upright = Smooth(upright_) * (1.0f - GetClimb());
  const float stride = GetStride(), run = GetRun(), time = GetTime();
  const float phase = GetGaitPhase();
  QuadrupedPose pose = BasePose(kScale);

  // It bounds: stretched out in the air after the hind feet pushed off, the
  // back is round when they swing past the front ones
  const float bounding = stride * (1.0f - 0.75f * GetClimb());
  const float take_off = glm::mix(kStepOff, kPushOff, run);
  const float flight = std::max(0.0f, (phase - take_off) / (1.0f - take_off));
  const float curl = std::cos(kTau * (phase - 0.42f));
  const float hop = bounding * glm::mix(kHopHeight, kBoundHeight, run) *
                    std::sin(kPi * flight);
  pose.arch = bounding * (0.1f + (0.3f + 0.25f * run) * curl) + 0.3f * search_ +
              0.12f * upright * (1.0f - GetAlert());
  pose.pitch = kRearAngle * upright + 0.45f * pose.arch * (1.0f - upright) +
               bounding * 0.22f * std::sin(kTau * (phase - 0.55f)) -
               0.12f * search_;
  pose.shift.y = hop - kHipDrop * upright - 0.02f * bounding * run -
                 0.012f * search_ - 0.035f * GetClimb();
  pose.bend = 0.05f * GetTurn() * (1.0f - upright);
  pose.sway = -0.03f * GetTurn() * (1.0f - upright);
  for (QuadrupedPose::Leg& leg : pose.legs) {
    leg.foot += pose.rotation * kUp * (0.5f * hop * kScale);
  }

  // The head stays about level and looks at the bear; it bobs while it nibbles
  // and is at the ground while it searches
  const float look = idle::Wander(1.7f * time, GetSeed() + 5u);
  const float chew = nibble_ * (0.03f + 0.05f * bite_) * std::sin(time * 21.0f);
  pose.head_yaw = GetHeadYaw() + 0.25f * look * (nibble_ * (1.0f - bite_)) +
                  0.18f * search_ * std::sin(time * 3.1f) + 0.06f * GetTurn();
  pose.head_pitch = GetHeadPitch() - chew - 0.25f * bite_ * upright -
                    search_ * (0.85f + 0.08f * std::sin(time * 13.0f)) -
                    0.3f * wash_ - 0.1f * stride + 0.25f * GetClimb();
  pose.head_roll = 0.12f * GetAlert() * idle::Wander(1.1f * time, GetSeed()) +
                   0.15f * wash_ * std::sin(time * 6.5f);
  pose.mouth = nibble_ * 0.5f * std::abs(std::sin(time * 21.0f));
  pose.blink = std::max(pose.blink, 0.85f * wash_);

  // The ears lie back when it runs, twitch now and then and turn to the bear
  for (std::uint32_t side = 0; side < 2; ++side) {
    float twitch = idle::Pulse(time, 2.3f, 0.16f, GetSeed() + 11u + side);
    pose.ears[side].back = 0.75f * run * stride + 0.35f * twitch +
                           0.3f * wash_ - 0.12f * GetAlert();
    pose.ears[side].out = 0.4f * twitch + 0.2f * (1.0f - GetAlert());
  }

  // The tail lies against its back when it sits, and beats like a whip when it
  // looks at the bear (first it freezes)
  const float freeze = Smooth((GetActivityTime() - 0.9f) / 0.4f);
  const float beat =
      GetAlert() * freeze * 0.32f * std::max(0.0f, std::sin(time * 2.3f));
  for (int i = 0; i < 3; ++i) {
    float lag = static_cast<float>(i) * 0.9f;
    float weight = 0.6f + 0.35f * static_cast<float>(i);
    pose.tail[i].yaw = 0.6f * tail_side_.Get() +
                       beat * 0.4f * weight * std::sin(time * 12.0f - lag);
    pose.tail[i].lift = beat * weight * std::sin(time * 12.0f - lag) +
                        0.04f * std::sin(time * 1.7f - lag) -
                        bounding * 0.12f * std::sin(kTau * phase - lag);
  }
  pose.tail[0].lift += tail_lift_.Get() + 0.2f * upright;
  pose.tail[1].lift += 0.25f * tail_lift_.Get() + 0.12f * upright;
  pose.tail[2].lift -= 0.35f * tail_lift_.Get();

  for (int side = 0; side < 2; ++side) {
    const float sign = side == 0 ? 1.0f : -1.0f;
    QuadrupedPose::Leg& arm = pose.legs[side];
    // The paws hang in front of its chest when it is upright, hold the nut (at
    // its mouth while it bites, they turn it) and rub over its face
    const float turning = std::sin(time * 6.0f);
    glm::vec3 hang = skeleton.shoulder + glm::vec3(-0.01f, -0.085f, 0.045f);
    glm::vec3 hold = skeleton.neck + glm::vec3(0.02f, -0.075f, 0.105f);
    glm::vec3 bite =
        skeleton.neck + glm::vec3(0.02f, -0.03f + 0.004f * sign * turning,
                                  0.115f + 0.004f * turning);
    glm::vec3 rub = skeleton.neck +
                    glm::vec3(0.034f, 0.012f + 0.035f * std::sin(time * 13.0f),
                              0.082f - 0.02f * std::sin(time * 13.0f));
    const float busy = std::max(nibble_, wash_);
    arm.free = upright * (1.0f - run * stride);
    arm.reach = glm::mix(glm::mix(hold, bite, bite_), rub, wash_);
    arm.reach_pitch = glm::mix(0.25f, 0.9f, wash_);
    arm.reach_turn = 0.55f;
    if (busy > 0.05f) {
      arm.to_head = true;
    } else {
      arm.reach = hang;
      arm.reach_pitch = -0.9f;
      arm.reach_turn = 0.1f;
    }
    arm.reach.x *= sign;

    // It scratches in the leaves with one paw after the other
    float scratch = time * 17.0f + (side == 0 ? 0.0f : kPi);
    arm.foot += pose.rotation *
                glm::vec3(0.0f, 0.022f * std::max(0.0f, std::cos(scratch)),
                          0.02f + 0.03f * std::sin(scratch)) *
                (dig_ * kScale);

    // The hind feet stand in front of the hips when it sits
    pose.legs[2 + side].foot += pose.rotation *
                                glm::vec3(0.012f * sign, 0.0f, kFeetForward) *
                                (upright * kScale);
  }

  std::vector<glm::mat4> parts = SolveQuadruped(skeleton, pose);
  // The nut between its paws (it is hidden in the body when there is none)
  glm::mat4 nut = parts[SquirrelModel::kBody];
  glm::vec3 between =
      0.5f * glm::vec3(parts[SquirrelModel::kFrontLeftPaw] *
                           glm::vec4(-0.004f, -0.01f, 0.032f, 1.0f) +
                       parts[SquirrelModel::kFrontRightPaw] *
                           glm::vec4(0.004f, -0.01f, 0.032f, 1.0f));
  if (nut_ > 0.05f) {
    nut =
        glm::translate(glm::mat4(1.0f), between) *
        glm::mat4_cast(pose.rotation *
                       glm::angleAxis(0.7f * std::sin(time * 1.1f) +
                                          0.4f * bite_ * std::sin(time * 6.0f),
                                      math::kForward)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(kScale));
  }
  parts.push_back(
      nut * glm::scale(glm::mat4(1.0f), glm::vec3(std::max(nut_, 0.01f))));
  return parts;
}

}  // namespace bibo::scene
