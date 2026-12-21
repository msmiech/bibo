#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <cstdint>
#include <vector>

#include "TestSupport.hpp"
#include "World/WaterMesh.hpp"
#include "World/WaterRipples.hpp"
#include "World/WaterWaves.hpp"

using bibo::world::OceanWaves;
using bibo::world::WaterMap;
using bibo::world::WaterRipples;
using Catch::Matchers::WithinAbs;
using glm::ivec2;
using glm::vec2;
using glm::vec3;

namespace water_mesh = bibo::world::water_mesh;

namespace {
const vec2 kWind = glm::normalize(vec2(0.8f, 0.6f));

/**
 * Points of the sea, far apart and at different times
 */
struct SeaSample {
  vec2 position;
  float time;
};

std::vector<SeaSample> SeaSamples(int count) {
  std::vector<SeaSample> samples;
  for (int i = 0; i < count; ++i) {
    float f = static_cast<float>(i);
    samples.push_back({vec2(std::sin(f * 1.7f) * 300.0f + f * 0.37f,
                            std::cos(f * 0.9f) * 250.0f),
                       f * 0.731f});
  }
  return samples;
}
}  // namespace

TEST_CASE("The swell of the sea is made of waves that run with the wind",
          "[water][waves]") {
  OceanWaves waves(kWind);

  SECTION("Every wave runs with the wind, the longer ones are faster") {
    float previous_speed = 1e9f;
    for (const OceanWaves::Wave& wave : waves.GetWaves()) {
      CHECK_THAT(glm::length(wave.direction), WithinAbs(1.0f, 1e-4f));
      CHECK(glm::dot(wave.direction, kWind) > 0.5f);
      CHECK_THAT(wave.number * wave.length, WithinAbs(6.2831853f, 1e-3f));
      float speed = wave.frequency / wave.number;
      CHECK(speed < previous_speed);  // they are sorted by their length
      CHECK(speed > 1.0f);
      previous_speed = speed;
    }
  }

  SECTION("Calm water does not move") {
    for (const SeaSample& sample : SeaSamples(50)) {
      CHECK(waves.Offset(sample.position, sample.time, 0.0f) == vec3(0.0f));
    }
  }

  SECTION(
      "The water goes up and down around its level, never higher than all "
      "crests at once, and less where less swell arrives") {
    float lowest = 0.0f, highest = 0.0f;
    double sum = 0.0;
    std::vector<SeaSample> samples = SeaSamples(4000);
    for (const SeaSample& sample : samples) {
      vec3 offset = waves.Offset(sample.position, sample.time, 1.0f);
      lowest = std::min(lowest, offset.y);
      highest = std::max(highest, offset.y);
      sum += offset.y;
      REQUIRE(std::abs(offset.y) <= waves.GetMaxHeight() + 1e-4f);
      vec3 half = waves.Offset(sample.position, sample.time, 0.5f);
      REQUIRE_THAT(glm::distance(half, 0.5f * offset), WithinAbs(0.0f, 1e-5f));
    }
    CAPTURE(lowest, highest);
    // Real waves: the bear goes up and down by more than half a meter
    CHECK(highest > 0.6f);
    CHECK(lowest < -0.6f);
    CHECK(std::abs(sum / static_cast<double>(samples.size())) < 0.05);
  }

  SECTION("The waves move as the time passes, the same way every time") {
    vec2 position(120.0f, -45.0f);
    CHECK(waves.Offset(position, 3.0f, 1.0f) ==
          OceanWaves(kWind).Offset(position, 3.0f, 1.0f));
    CHECK(glm::distance(waves.Offset(position, 3.0f, 1.0f),
                        waves.Offset(position, 4.0f, 1.0f)) > 0.05f);
  }

  SECTION("The surface never folds over itself") {
    // Points that rest next to each other stay in their order along both axes
    const float step = 0.05f;
    for (const SeaSample& sample : SeaSamples(3000)) {
      vec3 here = waves.Offset(sample.position, sample.time, 1.0f);
      vec3 along_x =
          waves.Offset(sample.position + vec2(step, 0.0f), sample.time, 1.0f);
      vec3 along_z =
          waves.Offset(sample.position + vec2(0.0f, step), sample.time, 1.0f);
      // At least a quarter of their distance in calm water is left
      REQUIRE(step + along_x.x - here.x > 0.25f * step);
      REQUIRE(step + along_z.z - here.z > 0.25f * step);
    }
  }

  SECTION(
      "The height at a position is the height of the point of the surface "
      "that is above it now") {
    WaterMap open_sea;
    for (const SeaSample& sample : SeaSamples(500)) {
      vec3 offset = waves.Offset(sample.position, sample.time, 1.0f);
      vec2 above = sample.position + vec2(offset.x, offset.z);
      REQUIRE_THAT(waves.Height(above, sample.time, open_sea),
                   WithinAbs(offset.y, 0.01f));
    }
  }
}

TEST_CASE("The water map is sampled like the texture of the shaders",
          "[water][waves]") {
  SECTION("Without a map the sea is open and deep everywhere") {
    WaterMap open_sea;
    CHECK(open_sea.Swell(vec2(123.0f, -456.0f)) == 1.0f);
    CHECK(open_sea.Depth(vec2(123.0f, -456.0f)) > 20.0f);
  }

  // 4 x 4 texels of 10 x 10 units from (100, 200) on: the ground rises along
  // x, the swell along z
  std::vector<float> ground, swell;
  for (int row = 0; row < 4; ++row) {
    for (int column = 0; column < 4; ++column) {
      ground.push_back(-3.0f + 2.0f * static_cast<float>(column));
      swell.push_back(0.25f * static_cast<float>(row));
    }
  }
  WaterMap map(vec2(100.0f, 200.0f), 40.0f, 4, 1.0f, ground, swell);

  SECTION("At the center of a texel it has the value of the texel") {
    CHECK_THAT(map.Swell(vec2(105.0f, 225.0f)), WithinAbs(0.5f, 1e-5f));
    CHECK_THAT(map.Depth(vec2(105.0f, 225.0f)), WithinAbs(4.0f, 1e-5f));
    CHECK_THAT(map.Depth(vec2(135.0f, 205.0f)), WithinAbs(-2.0f, 1e-5f));
  }
  SECTION("Between the centers it is interpolated") {
    CHECK_THAT(map.Swell(vec2(117.0f, 220.0f)), WithinAbs(0.375f, 1e-5f));
    CHECK_THAT(map.Depth(vec2(120.0f, 231.0f)), WithinAbs(1.0f, 1e-5f));
  }
  SECTION("Outside it goes on like at its border") {
    CHECK_THAT(map.Swell(vec2(50.0f, 500.0f)), WithinAbs(0.75f, 1e-5f));
    CHECK_THAT(map.Swell(vec2(120.0f, 100.0f)), WithinAbs(0.0f, 1e-5f));
    CHECK_THAT(map.Depth(vec2(-50.0f, 220.0f)), WithinAbs(4.0f, 1e-5f));
    CHECK_THAT(map.Depth(vec2(101.0f, 201.0f)), WithinAbs(4.0f, 1e-5f));
  }
}

namespace {
const float kCell = 0.25f;
const int kCells = 128;  // a window of 32 x 32 units

WaterRipples::Depth DeepEverywhere() {
  return [](vec2) { return 5.0f; };
}

void Run(WaterRipples& ripples, float seconds, vec2 center = vec2(0.0f)) {
  int steps = static_cast<int>(std::lround(seconds / WaterRipples::kStep));
  for (int i = 0; i < steps; ++i) {
    ripples.Update(WaterRipples::kStep, center);
  }
}

/**
 * How far from a point the water still moves (higher or lower than the
 * threshold), looking along +x and -z
 */
float RingRadius(const WaterRipples& ripples, vec2 from, float threshold) {
  float radius = 0.0f;
  for (float r = 0.0f; r < 15.0f; r += 0.5f * kCell) {
    if (std::abs(ripples.HeightAt(from + vec2(r, 0.0f))) > threshold ||
        std::abs(ripples.HeightAt(from - vec2(0.0f, r))) > threshold) {
      radius = r;
    }
  }
  return radius;
}

float Highest(const WaterRipples& ripples) {
  float highest = 0.0f;
  for (float height : ripples.GetHeights()) {
    highest = std::max(highest, std::abs(height));
  }
  return highest;
}
}  // namespace

TEST_CASE("Ripples spread on the water around the bear", "[water][ripples]") {
  WaterRipples ripples(kCells, kCell, DeepEverywhere());

  SECTION("Calm water stays calm and costs nothing") {
    Run(ripples, 1.0f);
    CHECK(ripples.IsCalm());
    unsigned version = ripples.GetVersion();
    Run(ripples, 1.0f);
    CHECK(ripples.GetVersion() == version);
    CHECK(Highest(ripples) == 0.0f);
    CHECK(ripples.HeightAt(vec2(1.0f, 2.0f)) == 0.0f);
    CHECK_THAT(ripples.GetSize(), WithinAbs(32.0f, 1e-4f));
  }

  SECTION("A splash is a dent with a rim that holds its water") {
    ripples.Update(0.0f, vec2(0.0f));
    ripples.Disturb(vec2(0.1f, 0.1f), 0.6f, 0.2f);
    CHECK_FALSE(ripples.IsCalm());
    CHECK(ripples.HeightAt(vec2(0.1f, 0.1f)) < -0.15f);
    CHECK(ripples.HeightAt(vec2(1.0f, 0.1f)) > 0.01f);
    CHECK(ripples.HeightAt(vec2(5.0f, 0.1f)) == 0.0f);
    double volume = 0.0;
    for (float height : ripples.GetHeights()) {
      volume += height;
    }
    CHECK(std::abs(volume) < 0.02);  // of a dent that holds about 3.6 cells
  }

  SECTION("It spreads as a ring at the speed of the ripples and fades") {
    ripples.Update(0.0f, vec2(0.0f));
    ripples.Disturb(vec2(0.0f), 0.5f, 0.2f);
    Run(ripples, 1.0f);
    // The front of the ring: where the water moves at least a fifth as much
    // as where it moves most
    float height_after_one = Highest(ripples);
    float after_one = RingRadius(ripples, vec2(0.0f), 0.2f * height_after_one);
    Run(ripples, 2.0f);
    float height_after_three = Highest(ripples);
    float after_three =
        RingRadius(ripples, vec2(0.0f), 0.2f * height_after_three);
    CAPTURE(after_one, after_three, height_after_one, height_after_three);
    CHECK_THAT(after_three - after_one,
               WithinAbs(2.0f * WaterRipples::kSpeed, 0.8f));
    // It gets lower as it gets wider, but it is still there
    CHECK(height_after_three < 0.7f * height_after_one);
    CHECK(height_after_three > 0.003f);
    // The middle is calm again, the ring is around it
    CHECK(std::abs(ripples.HeightAt(vec2(0.0f))) < 0.25f * height_after_three);

    Run(ripples, 40.0f);
    CHECK(ripples.IsCalm());
    CHECK(Highest(ripples) == 0.0f);
  }

  SECTION("The ripples are never higher than their limit") {
    ripples.Update(0.0f, vec2(0.0f));
    for (int i = 0; i < 200; ++i) {
      ripples.Disturb(vec2(0.0f), 0.6f, 0.2f);
      ripples.Update(WaterRipples::kStep, vec2(0.0f));
      REQUIRE(Highest(ripples) <= WaterRipples::kMaxHeight);
    }
  }

  SECTION("They stay where they are in the world when the window moves") {
    ripples.Update(0.0f, vec2(0.0f));
    ripples.Disturb(vec2(1.0f, -2.0f), 0.5f, 0.2f);
    Run(ripples, 0.8f);
    std::vector<vec2> points;
    std::vector<float> before;
    for (int i = 0; i < 40; ++i) {
      float f = static_cast<float>(i);
      points.push_back(vec2(1.0f, -2.0f) +
                       0.07f * f * vec2(std::cos(f), std::sin(f)));
      before.push_back(ripples.HeightAt(points.back()));
    }
    REQUIRE(Highest(ripples) > 0.01f);
    vec2 origin = ripples.GetOrigin();
    // A step of the bear is not enough, a few meters are
    ripples.Update(0.0f, vec2(0.6f, 0.3f));
    CHECK(ripples.GetOrigin() == origin);
    ripples.Update(0.0f, vec2(5.2f, -3.1f));
    CHECK(ripples.GetOrigin() != origin);
    // the bear is in the middle of the window, within a few cells
    vec2 middle = ripples.GetOrigin() + 0.5f * ripples.GetSize();
    CHECK(glm::distance(middle, vec2(5.2f, -3.1f)) < 3.0f);
    for (std::size_t i = 0; i < points.size(); ++i) {
      CAPTURE(points[i]);
      REQUIRE_THAT(ripples.HeightAt(points[i]), WithinAbs(before[i], 1e-6f));
    }

    // Far away they are gone
    Run(ripples, 0.1f, vec2(500.0f, 0.0f));
    CHECK(ripples.IsCalm());
    CHECK(Highest(ripples) == 0.0f);
  }

  SECTION("The water gets calm after the bear swam, also in other directions") {
    // The window follows the bear through its own ripples, they must not get
    // stuck at the border of the window
    for (vec2 direction : {vec2(1.0f, 0.0f), vec2(-1.0f, 0.0f),
                           vec2(0.0f, 1.0f), vec2(0.0f, -1.0f)}) {
      CAPTURE(direction);
      vec2 bear(0.0f);
      for (int i = 0; i < 20 * 60; ++i) {
        bear += 2.0f * WaterRipples::kStep * direction;
        if (i % 12 == 0) {
          ripples.Disturb(bear, 0.5f, 0.1f);
        }
        ripples.Update(WaterRipples::kStep, bear);
      }
      CHECK_FALSE(ripples.IsCalm());
      Run(ripples, 60.0f, bear);
      CHECK(ripples.IsCalm());
      CHECK(Highest(ripples) == 0.0f);
    }
  }
}

TEST_CASE("The shore throws the ripples back", "[water][ripples]") {
  // Land from x = 3 on, shallow water in front of it
  WaterRipples ripples(
      kCells, kCell, [](vec2 position) { return 0.4f * (3.0f - position.x); });
  ripples.Update(0.0f, vec2(0.0f));

  SECTION("Nothing splashes on land") {
    ripples.Disturb(vec2(6.0f, 0.0f), 0.6f, 0.2f);
    CHECK(ripples.IsCalm());
    CHECK(Highest(ripples) == 0.0f);
  }

  SECTION(
      "The ripples do not run onto the land, the water in front of it "
      "goes on moving") {
    ripples.Disturb(vec2(0.0f), 0.5f, 0.2f);
    Run(ripples, 4.0f);
    float on_land = 0.0f, at_shore = 0.0f;
    for (float z = -6.0f; z <= 6.0f; z += 0.125f) {
      for (float x = 3.3f; x < 12.0f; x += 0.125f) {
        on_land = std::max(on_land, std::abs(ripples.HeightAt(vec2(x, z))));
      }
      for (float x = 0.0f; x < 2.7f; x += 0.125f) {
        at_shore = std::max(at_shore, std::abs(ripples.HeightAt(vec2(x, z))));
      }
    }
    CHECK(on_land == 0.0f);
    CHECK(at_shore > 0.002f);
    // On the open side they are further away by now than the shore is
    CHECK(RingRadius(ripples, vec2(0.0f), 0.001f) > 6.0f);
  }
}

TEST_CASE("The grids of the water surface fit into each other",
          "[water][mesh]") {
  const int cells = 64;

  SECTION("Every level has a hole exactly where the level inside is") {
    for (int i = 0; i < 500; ++i) {
      float f = static_cast<float>(i);
      vec2 camera(std::sin(f * 1.3f) * 700.0f + 0.013f * f,
                  std::cos(f * 0.7f) * 650.0f - 0.027f * f);
      std::vector<water_mesh::Level> levels =
          water_mesh::PlaceLevels(camera, 0.5f, 5);
      REQUIRE(levels.size() == 5);
      CAPTURE(camera);
      for (std::size_t l = 0; l < levels.size(); ++l) {
        const water_mesh::Level& level = levels[l];
        CAPTURE(l);
        REQUIRE(level.cell_size == 0.5f * static_cast<float>(1 << l));
        // It moves in steps of two cells
        vec2 steps = level.center / (2.0f * level.cell_size);
        REQUIRE(steps == glm::round(steps));
        // The camera is in the middle, within two cells
        vec2 off = glm::abs(camera - level.center);
        REQUIRE(std::max(off.x, off.y) <= 2.0f * level.cell_size);
        if (l == 0) {
          continue;
        }
        const water_mesh::Level& inside = levels[l - 1];
        REQUIRE((level.hole_offset.x == 0 || level.hole_offset.x == 1));
        REQUIRE((level.hole_offset.y == 0 || level.hole_offset.y == 1));
        vec2 hole_low = level.center + (vec2(level.hole_offset) -
                                        static_cast<float>(cells / 4)) *
                                           level.cell_size;
        vec2 hole_high =
            hole_low + static_cast<float>(cells / 2) * level.cell_size;
        float half = static_cast<float>(cells / 2) * inside.cell_size;
        REQUIRE(hole_low == inside.center - half);
        REQUIRE(hole_high == inside.center + half);
      }
    }
  }

  SECTION("The triangles of a level cover every cell, but not the hole") {
    auto covered = [&](const std::vector<std::uint32_t>& indices) {
      // How many triangles each cell has
      std::vector<int> triangles(cells * cells, 0);
      REQUIRE(indices.size() % 3 == 0);
      for (std::size_t i = 0; i < indices.size(); i += 3) {
        ivec2 low(cells), high(0);
        for (int corner = 0; corner < 3; ++corner) {
          std::uint32_t index = indices[i + corner];
          REQUIRE(index <
                  static_cast<std::uint32_t>((cells + 1) * (cells + 1)));
          ivec2 vertex(static_cast<int>(index) % (cells + 1),
                       static_cast<int>(index) / (cells + 1));
          low = glm::min(low, vertex);
          high = glm::max(high, vertex);
        }
        REQUIRE(high - low == ivec2(1));  // half of one cell
        ++triangles[low.y * cells + low.x];
      }
      return triangles;
    };

    std::vector<int> full =
        covered(water_mesh::GridIndices(cells, false, ivec2(0)));
    CHECK(std::all_of(full.begin(), full.end(),
                      [](int count) { return count == 2; }));

    for (ivec2 offset : {ivec2(0, 0), ivec2(1, 0), ivec2(0, 1), ivec2(1, 1)}) {
      std::vector<int> ring =
          covered(water_mesh::GridIndices(cells, true, offset));
      for (int row = 0; row < cells; ++row) {
        for (int column = 0; column < cells; ++column) {
          bool hole = column >= cells / 4 + offset.x &&
                      column < 3 * cells / 4 + offset.x &&
                      row >= cells / 4 + offset.y &&
                      row < 3 * cells / 4 + offset.y;
          REQUIRE(ring[row * cells + column] == (hole ? 0 : 2));
        }
      }
    }
  }
}
