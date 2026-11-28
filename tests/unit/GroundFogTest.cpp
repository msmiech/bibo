#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <vector>

#include "Render/FrameUniforms.hpp"
#include "World/GroundFog.hpp"

using bibo::world::FoliageInteraction;
using bibo::world::GroundFog;
using Catch::Matchers::WithinAbs;
using glm::vec2;
using glm::vec3;

namespace {
const float kStep = 1.0f / 30.0f;
const float kTexel = GroundFog::kFieldExtent / GroundFog::kFieldTexels;
}  // namespace

TEST_CASE("The ground fog knows how fast the bodies that stir it move",
          "[fog]") {
  GroundFog fog;
  vec3 bear(10.0f, 0.5f, -4.0f);
  for (int i = 0; i < 30; ++i) {
    bear.x += 4.0f * kStep;
    fog.Update(kStep, {{bear, 1.3f}}, bear);
  }
  REQUIRE(fog.GetStirrers().size() == 1);
  CHECK_THAT(fog.GetStirrers()[0].velocity.x, WithinAbs(4.0f, 0.05f));
  CHECK_THAT(fog.GetStirrers()[0].velocity.y, WithinAbs(0.0f, 0.01f));
  CHECK(fog.GetStirrers()[0].center == bear);
  CHECK(fog.GetStirrers()[0].radius == 1.3f);

  // Moved back to the start: it did not run there, the fog is not swept along
  bear = vec3(-200.0f, 0.5f, 50.0f);
  fog.Update(kStep, {{bear, 1.3f}}, bear);
  REQUIRE(fog.GetStirrers().size() == 1);
  CHECK(fog.GetStirrers()[0].velocity == vec2(0.0f));

  // Standing still, the velocity goes down to nothing
  for (int i = 0; i < 30; ++i) {
    fog.Update(kStep, {{bear, 1.3f}}, bear);
  }
  CHECK(glm::length(fog.GetStirrers()[0].velocity) < 0.01f);
}

TEST_CASE("The field of the ground fog follows the bear in whole texels",
          "[fog]") {
  GroundFog fog;
  for (float x : {0.0f, 0.13f, 7.31f, -55.6f}) {
    vec3 bear(x, 2.0f, 3.0f * x + 1.7f);
    fog.Update(kStep, {{bear, 1.3f}}, bear);
    vec2 origin = fog.GetFieldOrigin();
    CAPTURE(x, origin.x, origin.y);
    // A multiple of a texel
    CHECK_THAT(origin.x / kTexel - std::round(origin.x / kTexel),
               WithinAbs(0.0f, 1e-3f));
    CHECK_THAT(origin.y / kTexel - std::round(origin.y / kTexel),
               WithinAbs(0.0f, 1e-3f));
    // The bear in the middle (within a texel)
    vec2 middle = origin + 0.5f * GroundFog::kFieldExtent;
    CHECK(std::abs(middle.x - bear.x) <= kTexel);
    CHECK(std::abs(middle.y - bear.z) <= kTexel);
  }
}

TEST_CASE("Only the bodies in the field stir the fog, the closest first",
          "[fog]") {
  GroundFog fog;
  vec3 bear(0.0f);
  std::vector<FoliageInteraction::Body> bodies = {
      {bear, 1.3f},
      {vec3(100.0f, 0.0f, 0.0f), 0.5f},       // far away
      {vec3(9.0f, 0.0f, 0.0f), 0.6f},         // in the field
      {vec3(3.0f, 0.0f, 0.0f), 0.6f, false},  // not there right now
      {vec3(0.0f, 0.0f, -5.0f), 0.4f}};       // closer
  for (int i = 0; i < GroundFog::kMaxStirrers + 2; ++i) {
    bodies.push_back({vec3(-20.0f, 0.0f, 1.0f * i - 4.0f), 0.5f});
  }
  fog.Update(kStep, bodies, bear);
  const std::vector<GroundFog::Stirrer>& stirrers = fog.GetStirrers();
  REQUIRE(stirrers.size() == static_cast<std::size_t>(GroundFog::kMaxStirrers));
  CHECK(stirrers[0].center == bear);
  CHECK(stirrers[1].center == vec3(0.0f, 0.0f, -5.0f));
  CHECK(stirrers[2].center == vec3(9.0f, 0.0f, 0.0f));
  for (const GroundFog::Stirrer& stirrer : stirrers) {
    CHECK(stirrer.center.x != 100.0f);
    CHECK(stirrer.center != vec3(3.0f, 0.0f, 0.0f));
  }
}

TEST_CASE("The simulation of the ground fog catches up with the time once",
          "[fog]") {
  GroundFog fog;
  CHECK(fog.TakeStepTime() == 0.0f);
  fog.Update(0.02f, {}, vec3(0.0f));
  fog.Update(0.03f, {}, vec3(0.0f));
  CHECK_THAT(fog.TakeStepTime(), WithinAbs(0.05f, 1e-6f));
  CHECK(fog.TakeStepTime() == 0.0f);
  // Not all of a long pause (e.g. loading) at once
  fog.Update(5.0f, {}, vec3(0.0f));
  float step = fog.TakeStepTime();
  CHECK(step > 0.0f);
  CHECK(step <= 0.25f);
}

TEST_CASE("The ground fog and its field go to the shaders with the frame",
          "[fog]") {
  GroundFog fog;
  fog.Update(kStep, {}, vec3(30.0f, 0.0f, -12.0f));
  bibo::render::FrameUniforms uniforms;
  fog.FillFrameUniforms(uniforms);
  CHECK(uniforms.ground_fog.x == GroundFog::kDensity);
  CHECK(uniforms.ground_fog.y == GroundFog::kLayerHeight);
  CHECK(uniforms.ground_fog.z == GroundFog::kDrawDistance);
  CHECK(uniforms.ground_fog_field.x == fog.GetFieldOrigin().x);
  CHECK(uniforms.ground_fog_field.y == fog.GetFieldOrigin().y);
  CHECK(uniforms.ground_fog_field.z == GroundFog::kFieldExtent);
  CHECK_THAT(uniforms.ground_fog_field.w * GroundFog::kFieldExtent,
             WithinAbs(1.0f, 1e-6f));
}

TEST_CASE(
    "The ground fog gathers in the hollows and on the low ground, not on the "
    "mountains, the open sea or in the caves",
    "[fog]") {
  const float sea = -0.5f;
  float hollow = GroundFog::Amount(2.0f, 8.0f, 100.0f, sea, false);
  float flat = GroundFog::Amount(2.0f, 2.0f, 100.0f, sea, false);
  float ridge = GroundFog::Amount(10.0f, 4.0f, 100.0f, sea, false);
  CHECK(hollow > flat);
  CHECK(flat > ridge);
  CHECK(ridge > 0.0f);
  CHECK(hollow <= 1.0f);
  // Higher up there is less of it, on the peaks none
  CHECK(GroundFog::Amount(30.0f, 30.0f, 300.0f, sea, false) < flat);
  CHECK(GroundFog::Amount(80.0f, 70.0f, 300.0f, sea, false) == 0.0f);
  // Over the water by the coast, not far out on the sea
  CHECK(GroundFog::Amount(sea, sea, -5.0f, sea, false) > 0.4f);
  CHECK(GroundFog::Amount(sea, sea, -60.0f, sea, false) == 0.0f);
  // Not under the roof of a cave
  CHECK(GroundFog::Amount(2.0f, 8.0f, 100.0f, sea, true) == 0.0f);

  // Its top: at the ground without fog, higher with more
  CHECK(GroundFog::Top(3.0f, 0.0f) == 3.0f);
  CHECK(GroundFog::Top(3.0f, 1.0f) == 3.0f + GroundFog::kTopHeight);
  CHECK(GroundFog::Top(3.0f, 0.5f) < GroundFog::Top(3.0f, 1.0f));
}

TEST_CASE(
    "The level of the ground fog comes from the lowest ground around, its "
    "amount from the average",
    "[fog]") {
  const int size = 9;
  // Flat ground at 5 with a pit at 1 in the middle and a peak at 20 in a
  // corner
  std::vector<float> heights(size * size, 5.0f);
  heights[4 * size + 4] = 1.0f;
  heights[0] = 20.0f;

  std::vector<float> lowest = GroundFog::Lowest(heights, size, 2);
  REQUIRE(lowest.size() == heights.size());
  CHECK(lowest[4 * size + 4] == 1.0f);
  CHECK(lowest[2 * size + 6] == 1.0f);  // two cells away along both axes
  CHECK(lowest[1 * size + 4] == 5.0f);  // three cells away
  CHECK(lowest[0] == 5.0f);             // the peak is not the lowest

  std::vector<float> average = GroundFog::Surroundings(heights, size, 1);
  REQUIRE(average.size() == heights.size());
  CHECK_THAT(average[4 * size + 4],
             WithinAbs((8.0f * 5.0f + 1.0f) / 9.0f, 1e-5f));
  CHECK_THAT(average[2 * size + 6], WithinAbs(5.0f, 1e-5f));
  // At the corner the border cells repeat outwards: 4 of the 9 are the peak
  CHECK_THAT(average[0], WithinAbs((4.0f * 20.0f + 5.0f * 5.0f) / 9.0f, 1e-5f));
}
