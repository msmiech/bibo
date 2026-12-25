#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <vector>

#include "Scene/Ambience.hpp"
#include "Scene/BearFeedback.hpp"
#include "Scene/Effects.hpp"
#include "Util/Math.hpp"

using bibo::scene::Ambience;
using bibo::scene::BearFeedback;
using bibo::scene::Effects;
using bibo::scene::Happening;
using Catch::Matchers::WithinAbs;
using glm::vec2;
using glm::vec3;
using Shape = Effects::Shape;
using Type = Happening::Type;

namespace {
const float kFrame = 1.0f / 60.0f;

long CountShape(const Effects& effects, Shape shape) {
  return std::ranges::count_if(
      effects.GetParticles(),
      [shape](const Effects::Particle& p) { return p.shape == shape; });
}

long CountType(const std::vector<Happening>& happenings, Type type) {
  return std::ranges::count_if(
      happenings, [type](const Happening& h) { return h.type == type; });
}

/**
 * A bear that moves as the test says, and what is seen and heard of it
 */
struct Watched {
  Effects effects;
  BearFeedback feedback;
  BearFeedback::State state;
  std::vector<Happening> happenings;

  void Run(float seconds) {
    for (float time = 0.0f; time < seconds - 1e-4f; time += kFrame) {
      state.paws += state.velocity * kFrame;
      feedback.Update(kFrame, state, effects, happenings);
    }
  }
  /**
   * Falls for a while, then stands
   */
  void Land(float speed) {
    state.airborne = true;
    state.velocity = vec3(0.0f, -speed, 0.0f);
    Run(0.5f);
    state.airborne = false;
    state.velocity = vec3(0.0f);
    Run(kFrame);
  }
};
}  // namespace

TEST_CASE("Every effect comes to an end by itself", "[effects]") {
  Effects effects;
  effects.Dust(vec3(0.0f), vec3(0.5f), 1.0f);
  effects.Spray(vec3(0.0f), 1.0f);
  effects.Burst(vec3(0.0f), vec3(1.0f), 20, 5.0f);
  effects.Glitter(vec3(0.0f), vec3(1.0f), 0.5f);
  effects.Ring(vec3(0.0f), vec3(1.0f), 3.0f, true);
  effects.Confetti(vec3(0.0f), 50);
  CHECK(CountShape(effects, Shape::kSpark) == 21);
  CHECK(CountShape(effects, Shape::kGroundRing) == 1);
  CHECK(CountShape(effects, Shape::kPaper) == 50);
  CHECK(CountShape(effects, Shape::kDrop) > 0);
  CHECK(CountShape(effects, Shape::kSoft) > 0);
  for (int i = 0; i < 5 * 60; ++i) {
    for (const Effects::Particle& particle : effects.GetParticles()) {
      REQUIRE(particle.GetOpacity() >= 0.0f);
      REQUIRE(particle.GetOpacity() <= 1.0f);
      REQUIRE(particle.GetSize() > 0.0f);
    }
    effects.Update(kFrame);
  }
  CHECK(effects.GetParticles().empty());
}

TEST_CASE("The effects never cost more than a fixed number of particles",
          "[effects]") {
  Effects effects;
  Effects::Particle particle;
  for (std::size_t i = 0; i < 3 * Effects::kMaxParticles; ++i) {
    particle.position.x = static_cast<float>(i);
    effects.Add(particle);
    REQUIRE(effects.GetParticles().size() <= Effects::kMaxParticles);
  }
  // The newest are kept
  CHECK(effects.GetParticles().back().position.x ==
        static_cast<float>(3 * Effects::kMaxParticles - 1));
}

TEST_CASE("The effects are the same every time and stand still in the pause",
          "[effects]") {
  Effects first, second;
  first.Confetti(vec3(1.0f), 30);
  second.Confetti(vec3(1.0f), 30);
  first.Update(kFrame);
  second.Update(kFrame);
  first.Update(0.0f);
  REQUIRE(first.GetParticles().size() == 30);
  for (std::size_t i = 0; i < 30; ++i) {
    CHECK(first.GetParticles()[i].position ==
          second.GetParticles()[i].position);
  }
}

TEST_CASE("A particle disappears below its floor", "[effects]") {
  Effects effects;
  Effects::Particle drop;
  drop.velocity = vec3(0.0f, -1.0f, 0.0f);
  drop.lifetime = 100.0f;
  drop.floor = -0.5f;
  effects.Add(drop);
  for (int i = 0; i < 25; ++i) {
    effects.Update(kFrame);
  }
  CHECK(effects.GetParticles().size() == 1);
  for (int i = 0; i < 10; ++i) {
    effects.Update(kFrame);
  }
  CHECK(effects.GetParticles().empty());
}

TEST_CASE("The bear is felt when it lands: the harder, the more",
          "[effects][bear]") {
  Watched soft, middle, hard;
  soft.Land(0.5f * BearFeedback::kMinLandingSpeed);
  CHECK(CountType(soft.happenings, Type::kLanding) == 0);
  CHECK(soft.effects.GetParticles().empty());

  middle.Land(12.0f);
  hard.Land(2.0f * BearFeedback::kHardLandingSpeed);
  REQUIRE(middle.happenings.size() == 1);
  REQUIRE(hard.happenings.size() == 1);
  CHECK(middle.happenings[0].type == Type::kLanding);
  CHECK(middle.happenings[0].strength < hard.happenings[0].strength);
  CHECK_THAT(hard.happenings[0].strength, WithinAbs(1.0f, 1e-4f));
  CHECK(middle.effects.GetParticles().size() <
        hard.effects.GetParticles().size());

  // Into the water: spray instead of dust (the splash is a sound of the scene)
  Watched wet;
  wet.state.water_depth = 1.0f;
  wet.Land(15.0f);
  CHECK(CountType(wet.happenings, Type::kLanding) == 0);
  CHECK(CountShape(wet.effects, Shape::kDrop) > 0);
}

TEST_CASE("Only a jump is a jump, not running over an edge",
          "[effects][bear]") {
  Watched bear;
  bear.Run(0.1f);
  bear.state.airborne = true;
  bear.state.velocity = vec3(8.0f, -0.5f, 0.0f);
  bear.Run(0.2f);
  CHECK(CountType(bear.happenings, Type::kJump) == 0);

  Watched jumping;
  jumping.Run(0.1f);
  jumping.state.airborne = true;
  jumping.state.velocity = vec3(0.0f, 12.0f, 0.0f);
  jumping.Run(0.2f);
  CHECK(CountType(jumping.happenings, Type::kJump) == 1);
}

TEST_CASE("The steps follow the distance the bear runs", "[effects][bear]") {
  Watched bear;
  bear.state.velocity = vec3(10.0f, 0.0f, 0.0f);
  bear.Run(5.6f);  // 56 m
  const long steps = CountType(bear.happenings, Type::kStep);
  CHECK(steps >= 19);
  CHECK(steps <= 20);

  // Not when it stands, slowly walks, flies or swims
  bear.happenings.clear();
  bear.state.velocity = vec3(0.5f * BearFeedback::kMinStepSpeed, 0.0f, 0.0f);
  bear.Run(5.0f);
  bear.state.velocity = vec3(10.0f, 0.0f, 0.0f);
  bear.state.airborne = true;
  bear.Run(1.0f);
  CHECK(CountType(bear.happenings, Type::kStep) == 0);
  bear.state.airborne = false;
  bear.state.swimming = true;
  bear.Run(3.0f);
  CHECK(CountType(bear.happenings, Type::kStep) == 0);
  CHECK(CountType(bear.happenings, Type::kStroke) >= 3);
}

TEST_CASE("The bear sees stars after it was knocked over", "[effects][bear]") {
  Watched bear;
  bear.Run(0.1f);
  bear.state.knocked_over = true;
  bear.Run(1.0f);
  CHECK(CountType(bear.happenings, Type::kKnockedOver) == 1);
  CHECK(CountShape(bear.effects, Shape::kStar) > 2);
}

TEST_CASE("Put somewhere else, the bear has not landed there",
          "[effects][bear]") {
  Watched bear;
  bear.state.airborne = true;
  bear.state.velocity = vec3(0.0f, -20.0f, 0.0f);
  bear.Run(0.5f);
  bear.feedback.Reset();
  bear.state = BearFeedback::State();
  bear.Run(0.1f);
  CHECK(bear.happenings.empty());
}

TEST_CASE("Butterflies live around the bear, only over land",
          "[effects][ambience]") {
  Effects effects;
  // An island with a beach at x = 10
  Ambience ambience({.land =
                         [](vec2 at, float& height) {
                           height = 2.0f;
                           return at.x < 10.0f;
                         },
                     .forest = [](vec2) { return 1.0f; }},
                    5u);
  bool leaf = false;
  vec3 bear(0.0f, 2.0f, 0.0f);
  for (int i = 0; i < 20 * 60; ++i) {
    bear.z += 4.0f * kFrame;
    ambience.Update(kFrame, bear, effects);
    effects.Update(kFrame);
    leaf = leaf || CountShape(effects, Shape::kLeaf) > 0;
    for (const Ambience::Butterfly& butterfly : ambience.GetButterflies()) {
      if (butterfly.scale > 0.02f) {
        const vec3 at = butterfly.position;
        CAPTURE(i, at);
        REQUIRE(at.x < 10.5f);
        REQUIRE(at.y > 2.0f);
        REQUIRE(glm::distance(vec2(at.x, at.z), vec2(bear.x, bear.z)) <
                Ambience::kRange + 1.0f);
      }
    }
  }
  CHECK(leaf);
  CHECK(ambience.GetButterflies().size() == Ambience::kButterflyCount);
}
