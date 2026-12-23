#include "SquirrelModel.hpp"

#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

#include "../Util/Math.hpp"

namespace bibo::scene {

using math::kUp;
using resources::SkinnedModel;

namespace {
const glm::vec3 kBackwards(0.0f, 0.0f, -1.0f);
// The body around this point, rounder at the haunches
const glm::vec3 kBodyCenter(0.0f, 0.165f, 0.0f);
const glm::vec3 kBodyRadii(0.072f, 0.07f, 0.175f);
const glm::vec3 kHaunches = glm::normalize(glm::vec3(0.0f, 0.3f, -0.95f));
// The head around this point (in the space of the head, the origin is the
// neck), the short muzzle forward and a bit down
const glm::vec3 kHeadCenter(0.0f, 0.025f, 0.045f);
const glm::vec3 kHeadRadii(0.052f, 0.05f, 0.06f);
const glm::vec3 kMuzzle = glm::normalize(glm::vec3(0.0f, -0.25f, 1.0f));
const float kEyeRadius = 0.016f;

// Colors (linear)
const glm::vec3 kRedColor(0.25f, 0.085f, 0.03f);
const glm::vec3 kBackColor(0.17f, 0.058f, 0.022f);
const glm::vec3 kBellyColor(0.62f, 0.56f, 0.47f);
const glm::vec3 kTailColor(0.24f, 0.072f, 0.022f);
const glm::vec3 kTailTipColor(0.13f, 0.04f, 0.015f);
const glm::vec3 kPawColor(0.1f, 0.045f, 0.03f);
const glm::vec3 kNoseColor(0.03f, 0.015f, 0.012f);
const glm::vec3 kClawColor(0.05f, 0.035f, 0.025f);

float BodyRadius(glm::vec3 direction) {
  float radius = 1.0f / glm::length(direction / kBodyRadii);
  // Round haunches, a slim chest
  radius +=
      0.03f * glm::smoothstep(0.35f, 0.95f, glm::dot(direction, kHaunches));
  radius -= 0.012f * glm::smoothstep(0.5f, 0.95f, direction.z);
  return radius;
}

float HeadRadius(glm::vec3 direction) {
  float taper = 1.0f - 0.3f * glm::smoothstep(0.3f, 0.95f, direction.z);
  float radius =
      1.0f /
      glm::length(direction / (kHeadRadii * glm::vec3(taper, taper, 1.0f)));
  float muzzle = glm::smoothstep(0.8f, 1.0f, glm::dot(direction, kMuzzle));
  return radius + 0.03f * std::pow(muzzle, 1.5f);
}

glm::vec3 HeadPoint(glm::vec3 direction) {
  return kHeadCenter + direction * HeadRadius(direction);
}

/**
 * The middle line of the tail (in the space of the tail): out of the body, up
 * behind the back and the tip curls backwards
 * @param t 0 at the root to 1 at the tip
 */
glm::vec3 TailLine(float t) {
  const glm::vec3 points[] = {{0.0f, -0.02f, 0.05f},  {0.0f, 0.0f, 0.0f},
                              {0.0f, 0.07f, -0.085f}, {0.0f, 0.2f, -0.1f},
                              {0.0f, 0.31f, -0.05f},  {0.0f, 0.36f, -0.085f},
                              {0.0f, 0.35f, -0.17f}};
  // Catmull-Rom spline through the inner points
  const int segments = 4;
  float s = std::clamp(t, 0.0f, 1.0f) * static_cast<float>(segments);
  int i = std::min(static_cast<int>(s), segments - 1);
  float u = s - static_cast<float>(i);
  const glm::vec3 &a = points[i], &b = points[i + 1], &c = points[i + 2],
                  &d = points[i + 3];
  return 0.5f * ((2.0f * b) + (c - a) * u +
                 (2.0f * a - 5.0f * b + 4.0f * c - d) * (u * u) +
                 (3.0f * b - a - 3.0f * c + d) * (u * u * u));
}

/**
 * A leg hanging from its joint (the origin) to the ground: the furry upper
 * leg, the thin lower leg and the foot with its toes
 */
void AddLeg(FurryModelBuilder& builder, float length, glm::vec3 upper_radii,
            float foot_length, int part) {
  builder.FurryEllipsoid(glm::vec3(0.0f, -0.3f * length, 0.0f), upper_radii,
                         kRedColor, 0.18f, -kUp, part);
  builder.FurryEllipsoid(glm::vec3(0.0f, -0.7f * length, 0.004f),
                         glm::vec3(0.016f, 0.3f * length, 0.018f),
                         glm::mix(kRedColor, kPawColor, 0.4f), 0.09f, -kUp,
                         part);
  glm::vec3 foot(0.0f, -length + 0.009f, 0.45f * foot_length);
  builder.Ellipsoid(foot, glm::vec3(0.017f, 0.009f, foot_length), 10, 6,
                    glm::vec4(kPawColor, 0.0f), SkinnedModel::kFur, part);
  for (int toe = 0; toe < 4; ++toe) {
    float x = (static_cast<float>(toe) - 1.5f) * 0.008f;
    builder.Ellipsoid(foot + glm::vec3(x, -0.002f, foot_length),
                      glm::vec3(0.003f, 0.003f, 0.009f), 6, 4,
                      glm::vec4(kClawColor, 0.0f), SkinnedModel::kClaw, part);
  }
}
}  // namespace

SquirrelModel SquirrelModel::Build() {
  SquirrelModel model;
  FurryModelBuilder builder(model);

  // Body: red-brown, darker along the back, the belly and the chest are white
  std::size_t first_body_triangle =
      builder.Sphere(36, 26, [&](glm::vec3 direction) {
        float belly = glm::smoothstep(-0.25f, -0.7f, direction.y) +
                      glm::smoothstep(0.75f, 0.95f, direction.z) *
                          glm::smoothstep(0.3f, -0.2f, direction.y);
        float back = glm::smoothstep(0.5f, 0.95f, direction.y);
        glm::vec3 color = glm::mix(glm::mix(kRedColor, kBackColor, back),
                                   kBellyColor, std::min(belly, 1.0f));
        return builder.Add(kBodyCenter + direction * BodyRadius(direction),
                           direction, glm::vec4(color, 0.24f),
                           SkinnedModel::kFur, kBody);
      });
  std::size_t last_body_triangle = builder.TriangleCount();
  builder.SmoothNormals(first_body_triangle, last_body_triangle);
  builder.GrowFur(first_body_triangle, last_body_triangle);

  // Head: red with a white chin and white rings around the eyes
  std::size_t first_head_triangle =
      builder.Sphere(32, 24, [&](glm::vec3 direction) {
        float white = glm::smoothstep(-0.2f, -0.65f, direction.y) *
                      glm::smoothstep(-0.3f, 0.3f, direction.z);
        float muzzle =
            glm::smoothstep(0.8f, 1.0f, glm::dot(direction, kMuzzle));
        glm::vec3 color = glm::mix(kRedColor, kBellyColor, white);
        return builder.Add(HeadPoint(direction), direction,
                           glm::vec4(color, glm::mix(0.17f, 0.07f, muzzle)),
                           SkinnedModel::kFur, kHead);
      });
  std::size_t last_head_triangle = builder.TriangleCount();
  builder.SmoothNormals(first_head_triangle, last_head_triangle);
  builder.GrowFur(first_head_triangle, last_head_triangle);
  // The fur follows the smoothed normals, backwards
  for (std::size_t v = 0; v < model.positions.size(); ++v) {
    model.combs[v] =
        FurryModelBuilder::CombAlong(model.normals[v], kBackwards - 0.3f * kUp);
  }

  // A small dark nose at the tip of the muzzle
  glm::vec3 nose_direction = glm::normalize(glm::vec3(0.0f, -0.15f, 1.0f));
  builder.Ellipsoid(HeadPoint(nose_direction) - nose_direction * 0.003f,
                    glm::vec3(0.011f, 0.009f, 0.009f), 10, 6,
                    glm::vec4(kNoseColor, 0.0f), SkinnedModel::kNose, kHead);

  for (float side : {1.0f, -1.0f}) {
    // Large dark eyes on the sides of the head
    glm::vec3 eye = glm::normalize(glm::vec3(0.72f * side, 0.3f, 0.62f));
    builder.Eye(HeadPoint(eye) - eye * 0.009f,
                glm::normalize(glm::vec3(0.75f * side, 0.1f, 0.65f)),
                kEyeRadius, kHead);

    // Ears with long tufts that point up
    glm::vec3 ear_direction =
        glm::normalize(glm::vec3(0.5f * side, 0.85f, -0.1f));
    glm::vec3 ear = HeadPoint(ear_direction);
    std::size_t first = builder.Sphere(10, 10, [&](glm::vec3 d) {
      // Narrower towards the tip
      glm::vec3 radii(0.02f * (1.0f - 0.6f * glm::smoothstep(-0.2f, 1.0f, d.y)),
                      0.04f, 0.011f);
      glm::vec3 normal = glm::normalize(d / radii);
      // The tuft: longer fur towards the tip
      float tuft = glm::smoothstep(-0.2f, 0.9f, d.y);
      return builder.Add(ear + glm::vec3(0.0f, 0.025f, 0.0f) + d * radii,
                         normal,
                         glm::vec4(glm::mix(kRedColor, kBackColor, tuft),
                                   glm::mix(0.1f, 0.42f, tuft)),
                         SkinnedModel::kFur, kHead, false,
                         FurryModelBuilder::CombAlong(normal, kUp));
    });
    builder.GrowFur(first, builder.TriangleCount());
  }

  // Legs (in the space of their joints): short front legs with little hands,
  // strong hind legs with long feet
  for (int part : {kFrontLeft, kFrontRight}) {
    AddLeg(builder, kSquirrelFrontLeg, glm::vec3(0.024f, 0.05f, 0.027f), 0.02f,
           part);
  }
  for (int part : {kHindLeft, kHindRight}) {
    AddLeg(builder, kSquirrelHindLeg, glm::vec3(0.038f, 0.065f, 0.055f), 0.04f,
           part);
  }

  // The bushy tail: a tube around its middle line, thin at the root, with long
  // fur that stands off to all sides, darker at the tip
  std::size_t first_tail = builder.Sphere(18, 26, [&](glm::vec3 d) {
    float t = std::acos(std::clamp(d.y, -1.0f, 1.0f)) / glm::pi<float>();
    glm::vec3 center = TailLine(t);
    glm::vec3 along = glm::normalize(TailLine(t + 0.01f) - TailLine(t - 0.01f));
    glm::vec3 side(1.0f, 0.0f, 0.0f);
    glm::vec3 out = glm::cross(along, side);
    float around = std::atan2(d.x, d.z);
    glm::vec3 ring = std::sin(around) * side + std::cos(around) * out;
    // (the sine of pi is not exactly 0: not below it)
    float thickness =
        0.006f + 0.036f * std::pow(std::max(0.0f, std::sin(glm::pi<float>() *
                                                           std::pow(t, 0.75f))),
                                   0.6f);
    glm::vec3 normal = glm::normalize(
        ring * std::sqrt(std::max(0.0f, 1.0f - d.y * d.y)) - along * d.y);
    glm::vec3 color =
        glm::mix(kTailColor, kTailTipColor, glm::smoothstep(0.55f, 1.0f, t));
    // The fur points out and towards the tip
    return builder.Add(
        center + ring * thickness, normal,
        glm::vec4(color, glm::mix(0.6f, 1.0f, glm::smoothstep(0.0f, 0.3f, t))),
        SkinnedModel::kFur, kTail, false,
        glm::normalize(normal + 0.9f * along));
  });
  std::size_t last_tail = builder.TriangleCount();
  builder.SmoothNormals(first_tail, last_tail);
  builder.GrowFur(first_tail, last_tail);
  return model;
}

}  // namespace bibo::scene
