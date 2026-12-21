#include <catch2/catch_get_random_seed.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <random>

#include "Resources/Model.hpp"
#include "TestSupport.hpp"
#include "Util/Math.hpp"
#include "Util/Util.hpp"

namespace math = bibo::math;
namespace util = bibo::util;
using bibo::resources::Model;
using bibo::test::IsNear;
using Catch::Matchers::WithinAbs;
using glm::mat4;
using glm::vec3;
using glm::vec4;

namespace {
// Reproducible with --rng-seed
std::mt19937& RandomEngine() {
  static std::mt19937 engine(Catch::getSeed());
  return engine;
}

aiMatrix4x4 RandomMatrix(bool affine) {
  std::uniform_real_distribution<float> value(-10.0f, 10.0f);
  aiMatrix4x4 m;
  for (unsigned int row = 0; row < 4; ++row) {
    for (unsigned int column = 0; column < 4; ++column) {
      m[row][column] = value(RandomEngine());
    }
  }
  if (affine) {
    m.d1 = m.d2 = m.d3 = 0.0f;
    m.d4 = 1.0f;
  }
  return m;
}
}  // namespace

TEST_CASE("Assimp matrices are converted to GLM matrices", "[math]") {
  SECTION("Identity") {
    CHECK(util::ConvertMatrix(aiMatrix4x4()) == mat4(1.0f));
  }

  SECTION("The translation ends up in the last column of the GLM matrix") {
    aiMatrix4x4 translation;
    aiMatrix4x4::Translation(aiVector3D(1.0f, 2.0f, 3.0f), translation);
    mat4 converted = util::ConvertMatrix(translation);
    CHECK(converted[3] == vec4(1.0f, 2.0f, 3.0f, 1.0f));
    CHECK(converted == glm::translate(mat4(1.0f), vec3(1.0f, 2.0f, 3.0f)));
  }

  SECTION("A rotation rotates in the same direction") {
    aiMatrix4x4 rotation;
    aiMatrix4x4::RotationZ(glm::radians(90.0f), rotation);
    CHECK_THAT(
        vec3(util::ConvertMatrix(rotation) * vec4(1.0f, 0.0f, 0.0f, 1.0f)),
        IsNear(vec3(0.0f, 1.0f, 0.0f), 1e-6f));
  }

  SECTION("Transforms points like the Assimp matrix") {
    std::uniform_real_distribution<float> coordinate(-100.0f, 100.0f);
    for (int i = 0; i < 100; ++i) {
      aiMatrix4x4 m = RandomMatrix(true);
      aiVector3D point(coordinate(RandomEngine()), coordinate(RandomEngine()),
                       coordinate(RandomEngine()));
      aiVector3D expected = m * point;

      vec3 actual =
          vec3(util::ConvertMatrix(m) * vec4(point.x, point.y, point.z, 1.0f));
      CAPTURE(i);
      REQUIRE_THAT(actual,
                   IsNear(vec3(expected.x, expected.y, expected.z), 1e-2f));
    }
  }

  SECTION("Converting a product is the product of the converted matrices") {
    for (int i = 0; i < 100; ++i) {
      aiMatrix4x4 a = RandomMatrix(false);
      aiMatrix4x4 b = RandomMatrix(false);
      CAPTURE(i);
      REQUIRE_THAT(
          util::ConvertMatrix(a * b),
          IsNear(util::ConvertMatrix(a) * util::ConvertMatrix(b), 1e-3f));
    }
  }
}

TEST_CASE(
    "The global transformation of a node includes the transformations of all "
    "its parents",
    "[math]") {
  aiNode root("root");
  aiMatrix4x4::Scaling(aiVector3D(2.0f), root.mTransformation);

  auto child = new aiNode("child");
  aiMatrix4x4::RotationZ(glm::radians(90.0f), child->mTransformation);
  root.addChildren(1, &child);

  auto grand_child = new aiNode("grandChild");
  aiMatrix4x4::Translation(aiVector3D(1.0f, 0.0f, 0.0f),
                           grand_child->mTransformation);
  child->addChildren(1, &grand_child);

  SECTION("Root node") {
    aiMatrix4x4 result = RandomMatrix(false);  // the previous value is ignored
    Model::TransformNode(&result, &root);
    CHECK(result == root.mTransformation);
  }

  SECTION("Nested node: parent transformations are applied after the own one") {
    aiMatrix4x4 result = RandomMatrix(false);
    Model::TransformNode(&result, grand_child);
    CHECK(result.Equal(root.mTransformation * child->mTransformation *
                           grand_child->mTransformation,
                       1e-6f));

    // Translated by 1 along x, rotated to the y axis and scaled by 2
    vec3 origin =
        vec3(util::ConvertMatrix(result) * vec4(0.0f, 0.0f, 0.0f, 1.0f));
    CHECK_THAT(origin, IsNear(vec3(0.0f, 2.0f, 0.0f), 1e-5f));
  }
}

TEST_CASE("Angles are wrapped to the shortest way around", "[math]") {
  CHECK_THAT(math::WrapAngle(0.5f), WithinAbs(0.5f, 1e-6f));
  CHECK_THAT(math::WrapAngle(math::kTau + 0.5f), WithinAbs(0.5f, 1e-5f));
  CHECK_THAT(math::WrapAngle(1.5f * math::kPi),
             WithinAbs(-0.5f * math::kPi, 1e-5f));
  CHECK_THAT(math::WrapAngle(-7.0f * math::kTau - 1.0f),
             WithinAbs(-1.0f, 1e-4f));
}

TEST_CASE("The curves for animations ease in and out", "[math]") {
  CHECK(math::Smooth(-1.0f) == 0.0f);
  CHECK(math::Smooth(0.5f) == 0.5f);
  CHECK(math::Smooth(2.0f) == 1.0f);
  // An animation of 4 seconds that blends in and out over 1 second
  CHECK(math::Envelope(-0.1f, 4.0f, 1.0f) == 0.0f);
  CHECK(math::Envelope(0.5f, 4.0f, 1.0f) == 0.5f);
  CHECK(math::Envelope(2.0f, 4.0f, 1.0f) == 1.0f);
  CHECK(math::Envelope(3.5f, 4.0f, 1.0f) == 0.5f);
  CHECK(math::Envelope(4.1f, 4.0f, 1.0f) == 0.0f);
}

TEST_CASE("The smooth minimum only differs where the values are close",
          "[math]") {
  CHECK(math::SmoothMin(1.0f, 5.0f, 2.0f) == 1.0f);
  CHECK(math::SmoothMin(5.0f, 1.0f, 2.0f) == 1.0f);
  CHECK_THAT(math::SmoothMin(1.0f, 1.0f, 2.0f), WithinAbs(0.5f, 1e-6f));
}

TEST_CASE("A value approaches its target by half per half-life", "[math]") {
  CHECK_THAT(math::Approach(0.0f, 8.0f, 0.5f, 0.5f), WithinAbs(4.0f, 1e-5f));
  float steps = 0.0f;
  for (int i = 0; i < 50; ++i) {
    steps = math::Approach(steps, 8.0f, 0.5f, 0.01f);
  }
  CHECK_THAT(steps, WithinAbs(4.0f, 1e-4f));
  CHECK(math::Approach(0.0f, 8.0f, 0.0f, 0.01f) == 8.0f);  // right away
}

TEST_CASE("The random numbers are the same with every compiler", "[math]") {
  // The engine is specified by the standard (the 10000th number of
  // std::mt19937 is 4123659995), the distributions are not
  std::mt19937 random;
  random.discard(9999);
  CHECK(math::Random01(random) ==
        static_cast<float>(4123659995u >> 8) / 16777216.0f);
  for (int i = 0; i < 1000; ++i) {
    float value = math::Uniform(random, -2.0f, 3.0f);
    CHECK((value >= -2.0f && value < 3.0f));
  }
}
