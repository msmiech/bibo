// How the animals move: feet that do not slide, legs that bend, bodies that
// bend in their joints, tails that swing, trunks they climb
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "Physics/Physics.hpp"
#include "Scene/Badger.hpp"
#include "Scene/BadgerModel.hpp"
#include "Scene/Beaver.hpp"
#include "Scene/BeaverModel.hpp"
#include "Scene/Footwork.hpp"
#include "Scene/IdleMotion.hpp"
#include "Scene/Limb.hpp"
#include "Scene/Quadruped.hpp"
#include "Scene/Raccoon.hpp"
#include "Scene/RaccoonModel.hpp"
#include "Scene/Squirrel.hpp"
#include "Scene/SquirrelModel.hpp"
#include "Scene/TrunkClimb.hpp"
#include "Scene/TrunkFinder.hpp"

using bibo::physics::PhysicsWorld;
using bibo::physics::ShapePart;
using bibo::scene::Badger;
using bibo::scene::BadgerModel;
using bibo::scene::Beaver;
using bibo::scene::BeaverModel;
using bibo::scene::FindTrunk;
using bibo::scene::Footwork;
using bibo::scene::FurryModel;
using bibo::scene::LimbBones;
using bibo::scene::LimbPose;
using bibo::scene::QuadrupedParts;
using bibo::scene::QuadrupedPose;
using bibo::scene::QuadrupedSkeleton;
using bibo::scene::Raccoon;
using bibo::scene::RaccoonModel;
using bibo::scene::Spring;
using bibo::scene::Squirrel;
using bibo::scene::SquirrelModel;
using bibo::scene::Trunk;
using bibo::scene::TrunkClimb;

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
const float kFrame = 1.0f / 60.0f;

bool Meadow(vec2 /*position*/, float& height) {
  height = 2.0f;
  return true;
}

vec3 OntoFloor(vec3 foot) { return vec3(foot.x, 0.0f, foot.z); }

vec3 Origin(const mat4& part) { return vec3(part[3]); }

/**
 * Every leg hangs together: the lower half starts where the upper one ends, the
 * paw where the lower half ends
 */
void CheckLegs(const QuadrupedSkeleton& skeleton, const std::vector<mat4>& pose,
               float scale) {
  const std::vector<vec3> joints = skeleton.Joints();
  for (int leg = 0; leg < QuadrupedParts::kLegCount; ++leg) {
    const int chain[] = {QuadrupedParts::Upper(leg), QuadrupedParts::Lower(leg),
                         QuadrupedParts::Paw(leg)};
    for (int i = 0; i < 2; ++i) {
      vec3 end = vec3(pose[chain[i]] *
                      vec4(joints[chain[i + 1]] - joints[chain[i]], 1.0f));
      CAPTURE(leg, i);
      REQUIRE(glm::distance(end, Origin(pose[chain[i + 1]])) < 0.02f * scale);
    }
  }
}

/**
 * How far the vertices of an animal get from the center of its bounds (in units
 * of the model)
 */
float Reach(const FurryModel& model, const std::vector<mat4>& pose, vec3 center,
            float scale) {
  const vec3 middle = vec3(pose[0] * vec4(center, 1.0f));
  float reach = 0.0f;
  for (std::size_t v = 0; v < model.positions.size(); v += 3) {
    reach =
        std::max(reach, glm::distance(model.Place(v, pose).position, middle));
  }
  return reach / scale;
}
}  // namespace

TEST_CASE("The feet of a walking animal stay where they were put down",
          "[animals][motion]") {
  const std::array<vec3, 4> homes = {
      vec3(0.2f, 0.0f, 0.4f), vec3(-0.2f, 0.0f, 0.4f), vec3(0.2f, 0.0f, -0.4f),
      vec3(-0.2f, 0.0f, -0.4f)};
  Footwork feet(homes);
  Footwork::Gait gait;
  gait.offsets = {0.0f, 0.5f, 0.75f, 0.25f};
  gait.duty = 0.7f;
  gait.stride = 0.8f;
  gait.lift = 0.12f;
  Footwork::Body body;
  feet.Place(body, OntoFloor);
  for (int foot = 0; foot < Footwork::kFeet; ++foot) {
    CHECK(glm::distance(feet.GetFoot(foot), homes[foot]) < 1e-4f);
  }

  const vec3 velocity(0.0f, 0.0f, 1.0f);
  int steps[4] = {};
  float highest = 0.0f;
  std::array<vec3, 4> last;
  std::array<bool, 4> stood = {};
  for (int i = 0; i < 6 * 60; ++i) {
    body.position += velocity * kFrame;
    feet.Update(kFrame, body, velocity, gait, OntoFloor);
    int standing = 0;
    for (int foot = 0; foot < Footwork::kFeet; ++foot) {
      const vec3 position = feet.GetFoot(foot);
      const bool stands = feet.GetSwing(foot) < 0.0f;
      standing += stands ? 1 : 0;
      if (stands && stood[foot]) {
        REQUIRE(glm::distance(position, last[foot]) < 1e-4f);  // no sliding
        REQUIRE(std::abs(position.y) < 1e-4f);
      }
      steps[foot] += stands && !stood[foot] ? 1 : 0;
      highest = std::max(highest, position.y);
      // Never far from where the body needs it
      REQUIRE(glm::distance(OntoFloor(position), body.position + homes[foot]) <
              0.75f * gait.stride);
      last[foot] = position;
      stood[foot] = stands;
    }
    REQUIRE(standing >= 2);
  }
  CAPTURE(highest);
  CHECK(highest > 0.7f * gait.lift);
  CHECK(highest < 1.3f * gait.lift);
  for (int count : steps) {
    CHECK(count >= 5);  // 6 m at 0.8 m per cycle
    CHECK(count <= 9);
  }

  // It stops: all feet come down
  for (int i = 0; i < 60; ++i) {
    feet.Update(kFrame, body, vec3(0.0f), gait, OntoFloor);
  }
  for (int foot = 0; foot < Footwork::kFeet; ++foot) {
    CHECK(feet.GetSwing(foot) < 0.0f);
    CHECK(std::abs(feet.GetFoot(foot).y) < 1e-4f);
  }
}

TEST_CASE("A limb bends so that its end is at the target, as far as it reaches",
          "[animals][motion]") {
  const LimbBones bones{vec3(0.0f, 1.0f, 0.0f), vec3(0.0f, 0.5f, 0.05f),
                        vec3(0.0f, 0.0f, 0.0f), vec3(0.0f, 0.0f, 1.0f)};
  const float upper = glm::distance(bones.root, bones.middle),
              lower = glm::distance(bones.middle, bones.end);
  const vec3 root(3.0f, 2.0f, -1.0f);
  for (float scale : {1.0f, 2.0f}) {
    CAPTURE(scale);
    for (vec3 target : {vec3(0.1f, -0.7f, 0.2f), vec3(0.0f, -0.5f, -0.3f),
                        vec3(-0.3f, 0.2f, 0.6f)}) {
      LimbPose pose = SolveLimb(bones, scale, root, root + scale * target,
                                vec3(0.0f, 0.0f, 1.0f));
      CHECK(glm::distance(pose.end, root + scale * target) < 0.01f * scale);
      CHECK(std::abs(glm::distance(root, pose.middle) - scale * upper) <
            0.01f * scale);
      CHECK(std::abs(glm::distance(pose.middle, pose.end) - scale * lower) <
            0.01f * scale);
      // The bones are turned to where the joints are
      vec3 along = pose.upper * (bones.middle - bones.root);
      CHECK(glm::dot(glm::normalize(along),
                     glm::normalize(pose.middle - root)) > 0.999f);
    }
    // Too far away: stretched towards it
    LimbPose pose =
        SolveLimb(bones, scale, root, root + vec3(0.0f, -9.0f, 0.0f),
                  vec3(0.0f, 0.0f, 1.0f));
    CHECK(glm::distance(root, pose.end) <= scale * (upper + lower) + 1e-3f);
    CHECK(glm::distance(root, pose.end) > 0.97f * scale * (upper + lower));
  }
}

TEST_CASE(
    "The paws of an animal stand where they should, its legs hang together",
    "[animals][motion]") {
  for (const QuadrupedSkeleton* skeleton :
       {&SquirrelModel::Skeleton(), &BadgerModel::Skeleton(),
        &RaccoonModel::Skeleton()}) {
    const std::vector<vec3> joints = skeleton->Joints();
    REQUIRE(joints.size() == QuadrupedParts::kPartCount);
    const std::array<vec3, 4> feet = skeleton->Feet();
    QuadrupedPose pose;
    pose.position = vec3(4.0f, 1.0f, -2.0f);
    pose.scale = 2.0f;
    for (int leg = 0; leg < QuadrupedParts::kLegCount; ++leg) {
      pose.legs[leg].foot = pose.position + pose.scale * feet[leg];
    }
    // At rest every part is where it was modelled
    std::vector<mat4> parts = SolveQuadruped(*skeleton, pose);
    REQUIRE(parts.size() == joints.size());
    for (std::size_t part = 0; part < parts.size(); ++part) {
      CAPTURE(part);
      CHECK(glm::distance(Origin(parts[part]),
                          pose.position + pose.scale * joints[part]) <
            0.02f * pose.scale);
    }
    // The body goes down, leans and bends: the paws stay
    std::vector<vec3> paws;
    for (int leg = 0; leg < QuadrupedParts::kLegCount; ++leg) {
      paws.push_back(Origin(parts[QuadrupedParts::Paw(leg)]));
    }
    pose.shift.y = -0.02f;
    pose.roll = 0.06f;
    pose.bend = 0.12f;
    pose.arch = 0.05f;
    parts = SolveQuadruped(*skeleton, pose);
    for (int leg = 0; leg < QuadrupedParts::kLegCount; ++leg) {
      CAPTURE(leg);
      CHECK(glm::distance(Origin(parts[QuadrupedParts::Paw(leg)]), paws[leg]) <
            0.02f * pose.scale);
    }
    CheckLegs(*skeleton, parts, pose.scale);
  }
}

TEST_CASE("The parts of an animal overlap smoothly where it bends",
          "[animals][motion]") {
  // Every vertex between two parts is moved by both of them
  const SquirrelModel model = SquirrelModel::Build();
  int blended = 0;
  for (std::size_t v = 0; v < model.positions.size(); ++v) {
    if (model.blend_weights[v] > 0.0f) {
      REQUIRE(model.blend_parts[v] != model.parts[v]);
      ++blended;
    }
  }
  CHECK(blended > static_cast<int>(model.positions.size()) / 20);

  // At rest the parts put every vertex where the model has it
  std::vector<mat4> rest;
  for (const vec3& joint : model.joints) {
    rest.push_back(glm::translate(mat4(1.0f), joint));
  }
  const std::vector<vec3> positions = model.RestPositions();
  for (std::size_t v = 0; v < positions.size(); ++v) {
    REQUIRE(glm::distance(model.Place(v, rest).position, positions[v]) < 1e-4f);
  }
  // Two parts that move apart: a vertex between them goes a part of the way
  std::vector<mat4> moved = rest;
  moved[SquirrelModel::kChest][3].y += 1.0f;
  int between = 0;
  for (std::size_t v = 0; v < positions.size(); ++v) {
    float up = model.Place(v, moved).position.y - positions[v].y;
    REQUIRE(up > -1e-4f);
    REQUIRE(up < 1.0f + 1e-4f);
    between += up > 0.1f && up < 0.9f ? 1 : 0;
  }
  CHECK(between > 50);
}

TEST_CASE(
    "Blinks and twitches happen once in a while, a spring swings and rests",
    "[animals][motion]") {
  namespace idle = bibo::scene::idle;
  int closed = 0, blinks = 0;
  bool was_closed = false;
  const int frames = 60 * 60;
  for (int i = 0; i < frames; ++i) {
    float blink = idle::Blink(static_cast<float>(i) * kFrame, 9u);
    REQUIRE(blink >= 0.0f);
    REQUIRE(blink <= 1.0f);
    REQUIRE(std::abs(idle::Wander(static_cast<float>(i) * kFrame, 9u)) <= 1.0f);
    bool is_closed = blink > 0.5f;
    blinks += is_closed && !was_closed ? 1 : 0;
    closed += is_closed ? 1 : 0;
    was_closed = is_closed;
  }
  CAPTURE(blinks, closed);
  CHECK(blinks > 12);  // in a minute
  CHECK(blinks < 22);
  CHECK(closed < frames / 15);

  Spring spring(9.0f);
  float highest = 0.0f;
  for (int i = 0; i < 3 * 60; ++i) {
    spring.Update(1.0f, kFrame);
    highest = std::max(highest, spring.Get());
  }
  CHECK(highest > 1.05f);  // it swings further
  CHECK(highest < 1.6f);
  CHECK(std::abs(spring.Get() - 1.0f) < 0.01f);
  // Long updates do not blow it up
  for (int i = 0; i < 50; ++i) {
    spring.Update(i % 2 == 0 ? -1.0f : 1.0f, 0.5f);
    REQUIRE(std::abs(spring.Get()) < 3.0f);
  }
}

TEST_CASE("An animal climbs a trunk, hides behind it and comes down again",
          "[animals][motion]") {
  const Trunk trunk{vec3(5.0f, 1.0f, 5.0f), 0.3f, 3.4f};
  const TrunkClimb::Speeds speeds;
  TrunkClimb climb;
  climb.Start(trunk, vec3(5.0f, 1.0f, 4.0f), 2.5f);
  CHECK(glm::distance(climb.GetPosition(), vec3(5.0f, 1.0f, 4.7f)) < 1e-3f);
  vec3 threat(5.0f, 2.0f, 0.0f);
  auto on_bark = [&]() {
    vec3 out = climb.GetPosition() - trunk.base;
    return std::abs(glm::length(vec2(out.x, out.z)) - trunk.radius) < 1e-3f;
  };
  for (int i = 0; i < 4 * 60; ++i) {
    climb.Update(kFrame, threat, false, speeds);
    REQUIRE(on_bark());
    REQUIRE_FALSE(climb.IsDown());
  }
  CHECK(climb.IsAtTop());
  CHECK(std::abs(climb.GetHeight() - 2.5f) < 0.1f);
  // The trunk is between it and the bear, its back away from the bark, its head
  // up
  CHECK(climb.GetPosition().z > trunk.base.z + 0.9f * trunk.radius);
  CHECK((climb.GetRotation() * vec3(0.0f, 1.0f, 0.0f)).z > 0.9f);
  CHECK((climb.GetRotation() * vec3(0.0f, 0.0f, 1.0f)).y > 0.9f);
  // Its feet are on the bark
  vec3 foot = climb.OntoBark(climb.GetPosition() + vec3(0.1f, 0.1f, 0.2f));
  CHECK(std::abs(glm::distance(vec2(foot.x, foot.z), vec2(5.0f)) -
                 trunk.radius) < 1e-3f);

  // The bear walks around the tree: so does the animal
  threat = vec3(10.0f, 2.0f, 5.0f);
  for (int i = 0; i < 3 * 60; ++i) {
    climb.Update(kFrame, threat, false, speeds);
    REQUIRE(on_bark());
  }
  CHECK(climb.GetPosition().x < trunk.base.x - 0.9f * trunk.radius);

  // Down head first
  bool head_first = false;
  for (int i = 0; i < 5 * 60 && !climb.IsDown(); ++i) {
    climb.Update(kFrame, threat, true, speeds);
    head_first =
        head_first || (climb.GetRotation() * vec3(0.0f, 0.0f, 1.0f)).y < -0.9f;
  }
  CHECK(climb.IsDown());
  CHECK(head_first);
}

TEST_CASE("A squirrel finds the next tree, not a rock and not towards the bear",
          "[animals][motion][physics]") {
  PhysicsWorld physics;
  physics.CreateStaticBox(vec3(0.0f, -1.0f, 0.0f), vec3(50.0f, 1.0f, 50.0f));
  auto capsule = [](float x, float z, float radius) {
    ShapePart part;
    part.type = ShapePart::kCapsule;
    part.position = vec3(x, 2.4f, z);
    part.half_height = 2.6f;
    part.radius = radius;
    return part;
  };
  auto ground = [](vec2) { return 0.0f; };
  const vec3 here(0.0f), bear(-6.0f, 1.0f, 0.0f);
  Trunk trunk;
  CHECK_FALSE(FindTrunk(physics, ground, here, bear, trunk));

  // A rock, a thick pillar and a tree next to the bear
  physics.CreateStaticSphere(vec3(3.0f, 0.5f, 3.0f), 1.2f);
  auto wrong = PhysicsWorld::BuildCompoundShape(
      {capsule(0.0f, 5.0f, 1.5f), capsule(-3.0f, 0.0f, 0.3f)});
  physics.AddStaticBody(*wrong);
  CHECK_FALSE(FindTrunk(physics, ground, here, bear, trunk));

  auto trees = PhysicsWorld::BuildCompoundShape(
      {capsule(1.0f, -4.5f, 0.27f), capsule(3.1f, -3.0f, 0.3f)});
  physics.AddStaticBody(*trees);
  REQUIRE(FindTrunk(physics, ground, here, bear, trunk));
  CAPTURE(trunk.base.x, trunk.base.z, trunk.radius);
  CHECK(glm::distance(trunk.base, vec3(3.1f, 0.0f, -3.0f)) < 0.05f);
  CHECK(std::abs(trunk.radius - 0.3f) < 0.01f);
  CHECK(trunk.height > 2.0f);
}

TEST_CASE("The bounds of the animals contain them whatever they do",
          "[animals][motion]") {
  // (they are not drawn when their bounds are out of sight)
  const vec3 nobody(1e6f, 0.0f, 1e6f);
  const int sample = 24;
  SECTION("Squirrel") {
    const SquirrelModel model = SquirrelModel::Build();
    Squirrel squirrel(Meadow, nullptr, [](vec3 from, vec3, Trunk& trunk) {
      trunk = {from + vec3(0.0f, 0.0f, 3.0f), 0.3f, 3.4f};
      return true;
    });
    REQUIRE(squirrel.Settle(vec2(0.0f), 5u));
    float reach = 0.0f;
    bool climbed = false;
    for (int i = 0; i < 40 * 60; ++i) {
      squirrel.Watch(i < 25 * 60 ? nobody
                                 : squirrel.GetPosition() + vec3(0, 0, -3.0f));
      squirrel.Update(kFrame);
      climbed =
          climbed || squirrel.GetActivity() == Squirrel::Activity::kClimbing;
      if (i % sample == 0) {
        std::vector<mat4> pose = squirrel.GetPose();
        CheckLegs(SquirrelModel::Skeleton(), pose, Squirrel::kScale);
        reach = std::max(reach, Reach(model, pose, SquirrelModel::kBoundsCenter,
                                      Squirrel::kScale));
      }
    }
    CHECK(climbed);
    CAPTURE(reach);
    CHECK(reach < SquirrelModel::kBoundsRadius);
  }
  SECTION("Badger") {
    const BadgerModel model = BadgerModel::Build();
    Badger badger(Meadow);
    REQUIRE(badger.Settle(vec2(0.0f), 5u));
    float reach = 0.0f;
    for (int i = 0; i < 60 * 60; ++i) {
      badger.Watch(i < 45 * 60 ? nobody
                               : badger.GetPosition() + vec3(0, 0, -4.0f));
      badger.Update(kFrame);
      if (i % sample == 0) {
        std::vector<mat4> pose = badger.GetPose();
        CheckLegs(BadgerModel::Skeleton(), pose, Badger::kScale);
        reach = std::max(reach, Reach(model, pose, BadgerModel::kBoundsCenter,
                                      Badger::kScale));
      }
    }
    CAPTURE(reach);
    CHECK(reach < BadgerModel::kBoundsRadius);
  }
  SECTION("Raccoons") {
    const RaccoonModel model = RaccoonModel::Build(1.35f);
    Raccoon fan(Meadow, 7u), chonk(Meadow, 8u, 1.35f);
    fan.ComeAndCheer(vec2(0.0f), vec2(6.0f, 0.0f));
    chonk.SitAt(vec3(20.0f, 2.0f, 0.0f), vec3(0.0f, 0.0f, 1.0f));
    float reach = 0.0f;
    for (int i = 0; i < 40 * 60; ++i) {
      if (i % 600 == 599) {
        fan.Cheer();
        chonk.Cheer();
      }
      chonk.SetTalking(i > 20 * 60 && i < 25 * 60);
      fan.Update(kFrame, vec3(6.0f, 3.0f, 8.0f));
      chonk.Update(kFrame, vec3(20.0f, 3.0f, 6.0f));
      for (const Raccoon* raccoon : {&fan, &chonk}) {
        if (i % sample == 0) {
          std::vector<mat4> pose = raccoon->GetPose();
          CheckLegs(RaccoonModel::Skeleton(), pose, Raccoon::kScale);
          reach = std::max(
              reach,
              Reach(model, pose, RaccoonModel::kBoundsCenter, Raccoon::kScale));
        }
      }
    }
    CAPTURE(reach);
    CHECK(reach < RaccoonModel::kBoundsRadius);
  }
  SECTION("Beaver") {
    const BeaverModel model = BeaverModel::Build();
    Beaver beaver(vec3(0.0f, 2.0f, 0.0f), vec3(0.0f, 0.0f, 1.0f));
    float reach = 0.0f;
    for (int i = 0; i < 40 * 60; ++i) {
      if (i == 30 * 60) {
        beaver.Cheer();
      }
      beaver.SetTalking(i > 20 * 60 && i < 28 * 60);
      beaver.Update(kFrame, i < 12 * 60 ? nobody : vec3(0.0f, 3.0f, 5.0f));
      if (i % sample == 0) {
        reach =
            std::max(reach, Reach(model, beaver.GetPose(),
                                  BeaverModel::kBoundsCenter, Beaver::kScale));
      }
    }
    CAPTURE(reach);
    CHECK(reach < BeaverModel::kBoundsRadius);
  }
}
