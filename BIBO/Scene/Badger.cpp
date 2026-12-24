#include "Badger.hpp"

#include <algorithm>
#include <cmath>

#include "../Util/Math.hpp"
#include "BadgerModel.hpp"
#include "IdleMotion.hpp"

namespace bibo::scene {

using math::Approach;
using math::kPi;
using math::kTau;
using math::kUp;

namespace {
// Strokes of its paws while it digs (radians per second, one turn: a stroke of
// each), it digs this long and then sniffs in the hole (seconds)
const float kDigRate = 11.0f, kDigTime = 2.2f, kDigRound = 3.1f;
// The earth it throws up: this many crumbs with every stroke, in the air for
// this long
const int kClodsPerStroke = 3;
const float kClodTime = 0.6f;

std::array<glm::vec3, 4> Feet() {
  std::array<glm::vec3, 4> feet = BadgerModel::Skeleton().Feet();
  for (glm::vec3& foot : feet) {
    foot *= Badger::kScale;
  }
  return feet;
}

// 0 to 1: how hard it digs right now, it stops to sniff every now and then
float Digging(float time) {
  float t = std::fmod(time, kDigRound);
  return math::Envelope(t, kDigTime, 0.2f);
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
  // It walks with one foot after the other and gallops when it runs
  habits.walk = {.offsets = {0.25f, 0.75f, 0.0f, 0.5f},
                 .duty = 0.62f,
                 .stride = 0.3f * kScale,
                 .lift = 0.035f * kScale};
  habits.run = {.offsets = {0.0f, 0.14f, 0.5f, 0.62f},
                .duty = 0.36f,
                .stride = 0.5f * kScale,
                .lift = 0.05f * kScale};
  habits.turn_rate = 2.6f;
  habits.rest_min = 3.0f;
  habits.rest_max = 8.0f;
  habits.max_slope = 0.8f;
  habits.head_height = 0.2f * kScale;
  return habits;
}

Badger::Badger(Ground ground, Path path)
    : Roamer(MakeHabits(), Feet(), std::move(ground), std::move(path)) {}

bool Badger::IsScratching() const {
  // In the second half of a rest without digging
  return GetActivity() == Activity::kResting && GetRestCount() % 3 == 2 &&
         GetActivityTime() > 1.8f && GetActivityTime() < 4.2f;
}

void Badger::Animate(float time_delta) {
  dig_ = Approach(dig_, IsDigging() ? 1.0f : 0.0f, 0.15f, time_delta);
  bool idle_rest = GetActivity() == Activity::kResting && !IsDigging();
  sniff_ = Approach(sniff_, idle_rest && !IsScratching() ? 1.0f : 0.0f, 0.18f,
                    time_delta);
  scratch_ = Approach(scratch_, IsScratching() ? 1.0f : 0.0f, 0.1f, time_delta);
}

glm::vec3 Badger::GetColliderCenter() const {
  return GetPosition() + kUp * (0.2f * kScale);
}

float Badger::GetColliderRadius() const { return 0.19f * kScale; }

std::vector<Badger::Clod> Badger::GetClods() const {
  std::vector<Clod> clods;
  if (!IsDigging()) {
    return clods;
  }
  // Every stroke throws a few of them: where they are follows from when their
  // stroke was
  const glm::vec3 forward = GetDirection();
  const glm::vec3 left(forward.z, 0.0f, -forward.x);
  const float now = GetActivityTime(), interval = kPi / kDigRate;
  for (int stroke = static_cast<int>(now / interval);
       stroke >= 0 && now - static_cast<float>(stroke) * interval < kClodTime;
       --stroke) {
    const float start = static_cast<float>(stroke) * interval;
    if (start < 0.5f || Digging(start) < 0.8f) {
      continue;
    }
    const float t = now - start;
    world::noise::Random random(world::noise::Hash(stroke, 7, GetSeed()));
    for (int k = 0; k < kClodsPerStroke; ++k) {
      float side = stroke % 2 == 0 ? 1.0f : -1.0f;
      glm::vec3 from =
          GetPosition() + (forward * 0.17f + left * (0.09f * side)) * kScale;
      // Back between its hind legs and to the sides
      glm::vec3 velocity = -forward * random.Range(0.6f, 1.9f) +
                           left * (side * random.Range(0.1f, 0.9f)) +
                           kUp * random.Range(1.1f, 2.3f);
      Clod clod;
      clod.position = from + velocity * t - kUp * (0.5f * 9.0f * t * t);
      clod.size = random.Range(0.012f, 0.03f);
      if (clod.position.y > GetPosition().y - 0.03f) {
        clods.push_back(clod);
      }
    }
  }
  return clods;
}

std::vector<glm::mat4> Badger::GetPose() const {
  const float time = GetTime(), alert = GetAlert();
  const float phase = GetGaitPhase();
  const float run = GetRun() * GetStride();
  const float walk = GetStride() * (1.0f - GetRun());
  const float cycle = kTau * phase;
  const float digging = dig_ * Digging(GetActivityTime());
  QuadrupedPose pose = BasePose(kScale);

  // It waddles when it walks: the body rolls onto the side that carries it, the
  // hips swing, the back bends the other way. It rocks when it gallops.
  pose.roll = walk * 0.075f * std::sin(cycle + 0.6f) +
              0.05f * digging * std::sin(GetActivityTime() * kDigRate) +
              0.1f * scratch_;
  pose.sway = walk * 0.07f * std::sin(cycle) - 0.05f * GetTurn();
  pose.bend =
      -walk * 0.11f * std::sin(cycle) + 0.13f * GetTurn() + 0.3f * scratch_;
  float curl = std::cos(kTau * (phase - 0.45f));
  pose.arch = run * (0.06f + 0.24f * curl) + 0.24f * dig_ - 0.05f * alert -
              0.08f * sniff_;
  pose.pitch = 0.45f * run * (0.24f * curl) +
               run * 0.1f * std::sin(kTau * (phase - 0.55f)) - 0.08f * dig_ +
               0.05f * alert + 0.16f * scratch_;
  pose.shift.y = walk * 0.006f * std::sin(2.0f * cycle) +
                 run * 0.025f * std::sin(cycle - 0.5f) - 0.012f * dig_ -
                 0.045f * scratch_;

  // The head: low while it walks (it follows its nose from side to side), down
  // in the hole while it digs and sniffs there, up in the wind, and up and
  // towards the bear while it watches it
  const float quick = std::sin(time * 13.0f) *
                      std::max(0.0f, std::sin(time * 1.3f));  // sniffing
  const float in_hole = dig_ - digging;
  pose.head_yaw = GetHeadYaw() + walk * 0.16f * std::sin(0.5f * cycle + time) +
                  0.22f * in_hole * std::sin(time * 2.7f) +
                  0.45f * sniff_ * idle::Wander(1.1f * time, GetSeed()) +
                  0.45f * scratch_ + 0.1f * GetTurn();
  pose.head_pitch =
      GetHeadPitch() + 0.06f * alert -
      (1.0f - alert) * (0.2f + 0.35f * walk + 0.45f * dig_ - 0.05f * run) +
      0.5f * sniff_ + 0.04f * quick * (1.0f + in_hole);
  pose.head_roll = 0.1f * alert * idle::Wander(0.8f * time, GetSeed() + 3u) -
                   0.35f * scratch_ +
                   0.05f * digging * std::sin(time * kDigRate);
  pose.mouth = 0.12f * std::max(0.0f, quick) * std::max(alert, sniff_);
  pose.blink = std::max(pose.blink, 0.9f * scratch_);
  for (std::uint32_t side = 0; side < 2; ++side) {
    float twitch = idle::Pulse(time, 3.7f, 0.2f, GetSeed() + 17u + side);
    pose.ears[side].back = 0.6f * run + 0.4f * twitch + 0.25f * dig_;
    pose.ears[side].out = 0.35f * twitch;
  }
  // The short tail wags with the hips, and trembles while it digs
  for (int i = 0; i < 3; ++i) {
    pose.tail[i].yaw =
        (0.08f + 0.16f * walk) * std::sin(cycle * walk + time * 2.6f) -
        0.04f * GetTurn();
    pose.tail[i].lift = 0.1f * run + 0.05f * digging * std::sin(time * 22.0f);
  }
  pose.tail[0].lift += 0.12f * alert - 0.25f * (1.0f - alert) * (1.0f - run);

  // The front paws dig in turns: forward through the air, back through the
  // earth
  for (int side = 0; side < 2; ++side) {
    float stroke = GetActivityTime() * kDigRate + (side == 0 ? 0.0f : kPi);
    glm::vec3 paw(0.0f, 0.075f * std::max(0.0f, std::cos(stroke)),
                  0.05f + 0.065f * std::sin(stroke));
    pose.legs[side].foot += pose.rotation * paw * (digging * kScale);
    pose.legs[side].toes_down =
        std::max(pose.legs[side].toes_down,
                 digging * (0.45f + 0.35f * std::cos(stroke)));
  }
  // The left hind leg scratches the neck
  QuadrupedPose::Leg& hind = pose.legs[2];
  hind.free = scratch_;
  hind.reach = glm::vec3(0.16f, 0.17f + 0.02f * std::sin(time * 27.0f),
                         0.0f + 0.03f * std::sin(time * 27.0f));
  hind.reach_pitch = 0.5f + 0.25f * std::sin(time * 27.0f);
  return SolveQuadruped(BadgerModel::Skeleton(), pose);
}

}  // namespace bibo::scene
