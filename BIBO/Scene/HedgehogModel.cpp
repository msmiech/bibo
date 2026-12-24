#include "HedgehogModel.hpp"

#include <algorithm>
#include <cmath>

#include "../Resources/SkinnedModel.hpp"
#include "../Util/Math.hpp"

namespace bibo::scene {

using math::kUp;
using math::SmoothMin;
using resources::SkinnedModel;

namespace {
// The body is a dome around this point, flat underneath
const glm::vec3 kCenter(0.0f, kHedgehogBodyHeight, -0.09f);
const glm::vec3 kRadii(0.33f, 0.27f, 0.39f);
const float kBellyHeight = 0.04f;
const glm::vec3 kBackwards(0.0f, 0.0f, -1.0f);
const float kEyeRadius = 0.03f;

// Colors (linear)
// the light parts of the spines (the shader adds the dark band)
const glm::vec3 kSpineColor(0.36f, 0.29f, 0.19f);
const glm::vec3 kFaceColor(0.36f, 0.26f, 0.16f);
const glm::vec3 kMaskColor(0.1f, 0.062f, 0.04f);
const glm::vec3 kBellyColor(0.27f, 0.21f, 0.14f);
const glm::vec3 kSkinColor(0.13f, 0.085f, 0.07f);  // bare feet
const glm::vec3 kNoseColor(0.02f, 0.015f, 0.014f);
const glm::vec3 kClawColor(0.2f, 0.16f, 0.12f);

/**
 * The surface of the body in a direction from its center
 */
glm::vec3 BodyPoint(glm::vec3 direction) {
  float radius = 1.0f / glm::length(direction / kRadii);
  if (direction.y < 0.0f) {
    radius = SmoothMin(
        radius, (kCenter.y - kBellyHeight) / std::max(-direction.y, 1e-3f),
        0.04f);
  }
  return kCenter + direction * radius;
}

/**
 * > 0 at the front, where the head comes out, < 0 where the spines grow (they
 * cover the forehead like a cap and reach further forward on top)
 */
float FrontSide(glm::vec3 direction) {
  return direction.z - (0.62f + 0.36f * std::max(direction.y, 0.0f));
}
}  // namespace

const std::array<glm::vec3, HedgehogModel::kPartCount>&
HedgehogModel::Joints() {
  const float side = kHedgehogFootSide, front = kHedgehogFootFront,
              back = kHedgehogFootBack;
  static const std::array<glm::vec3, kPartCount> kJoints = {
      glm::vec3(0.0f),
      glm::vec3(side, 0.0f, front),
      glm::vec3(-side, 0.0f, front),
      glm::vec3(side, 0.0f, back),
      glm::vec3(-side, 0.0f, back),
      kHedgehogNeck,
      glm::vec3(0.087f, 0.222f, 0.352f),
      glm::vec3(-0.087f, 0.222f, 0.352f),
      glm::vec3(0.128f, 0.318f, 0.25f),
      glm::vec3(-0.128f, 0.318f, 0.25f)};
  return kJoints;
}

HedgehogModel HedgehogModel::Build() {
  using LoftPoint = FurryModelBuilder::LoftPoint;
  using LoftLook = FurryModelBuilder::LoftLook;
  HedgehogModel model;
  model.joints.assign(Joints().begin(), Joints().end());
  FurryModelBuilder builder(model);

  // Body: spines on the back and the sides, short fur on the belly and around
  // the neck
  std::size_t first_body_triangle =
      builder.Sphere(72, 44, [&](glm::vec3 direction) {
        float front = FrontSide(direction);
        bool belly = direction.y < -0.6f + 0.25f * std::max(direction.z, 0.0f);
        bool spine = front < 0.0f && !belly;
        glm::vec4 color(kBellyColor, 0.8f);
        if (spine) {
          // Shorter at the edge of the spines
          float edge = glm::smoothstep(0.0f, 0.14f, -front) *
                       glm::smoothstep(-0.6f, -0.35f, direction.y);
          color = glm::vec4(kSpineColor, glm::mix(0.5f, 1.0f, edge));
        }
        return builder.Add(BodyPoint(direction), direction, color,
                           SkinnedModel::kFur, kBody, spine);
      });
  std::size_t last_body_triangle = builder.TriangleCount();
  builder.SmoothNormals(first_body_triangle, last_body_triangle);
  builder.GrowFurAndSpines(first_body_triangle, last_body_triangle);

  // The head, from inside of the body to the tip of the snout, which points up
  // a bit: light brown with a dark mask from the eyes to the nose
  builder.Loft({{{0.0f, 0.215f, 0.1f}, 0.12f, 0.12f, 0.11f},
                {{0.0f, 0.212f, 0.19f}, 0.158f, 0.145f, 0.125f},
                {{0.0f, 0.198f, 0.28f}, 0.142f, 0.12f, 0.105f},
                {{0.0f, 0.172f, 0.365f}, 0.096f, 0.078f, 0.07f},
                {{0.0f, 0.152f, 0.435f}, 0.058f, 0.047f, 0.044f},
                {{0.0f, 0.15f, 0.5f}, 0.036f, 0.031f, 0.029f},
                {{0.0f, 0.157f, 0.535f}, 0.025f, 0.021f, 0.02f}},
               {{kHead, 0.0f}}, 30, 4, [](const LoftPoint& point) {
                 float x = std::abs(point.position.x);
                 float around_eye = glm::length(
                     (glm::vec3(x, point.position.y, point.position.z) -
                      glm::vec3(0.085f, 0.21f, 0.375f)) /
                     glm::vec3(0.05f, 0.045f, 0.075f));
                 float snout = glm::smoothstep(3.6f, 5.2f, point.t);
                 float mask = std::max(
                     snout, 1.0f - glm::smoothstep(0.6f, 1.3f, around_eye));
                 float length =
                     glm::mix(0.6f, 0.1f, glm::smoothstep(2.4f, 5.0f, point.t));
                 return LoftLook{
                     glm::vec4(glm::mix(kFaceColor, kMaskColor, mask), length),
                     kBackwards - 0.2f * kUp, 0.05f};
               });
  // Wet nose at the tip of the snout
  builder.Ellipsoid(glm::vec3(0.0f, 0.162f, 0.549f) - kHedgehogNeck,
                    glm::vec3(0.031f, 0.026f, 0.025f), 14, 10,
                    glm::vec4(kNoseColor, 0.0f), SkinnedModel::kNose, kHead);

  for (int side = 0; side < 2; ++side) {
    const float sign = side == 0 ? 1.0f : -1.0f;
    // Dark shiny eyes
    builder.Eye(glm::vec3(0.0f),
                glm::normalize(glm::vec3(0.62f * sign, 0.12f, 0.78f)),
                kEyeRadius, kEyeLeft + side);

    // Round ears just in front of the spines
    std::size_t first = builder.Sphere(14, 10, [&](glm::vec3 d) {
      const glm::vec3 radii(0.047f, 0.05f, d.z > 0.0f ? 0.008f : 0.018f);
      glm::vec3 normal = glm::normalize(d / radii);
      // Dark inside
      float inside = glm::smoothstep(0.1f, 0.5f, d.z);
      return builder.Add(
          glm::vec3(0.0f, 0.025f, 0.0f) + d * radii, normal,
          glm::vec4(glm::mix(kFaceColor * 0.9f, kMaskColor, inside),
                    glm::mix(0.16f, 0.05f, inside)),
          SkinnedModel::kFur, kEarLeft + side, false,
          FurryModelBuilder::CombAlong(normal, kUp));
    });
    builder.GrowFur(first, builder.TriangleCount());
  }

  // Short legs with fur, bare feet and claws, each in the space of its foot
  for (int part = kFootFrontLeft; part <= kFootHindRight; ++part) {
    const bool front = part <= kFootFrontRight;
    builder.FurryEllipsoid(glm::vec3(0.0f, 0.085f, -0.012f),
                           glm::vec3(0.05f, 0.07f, 0.055f), kBellyColor * 0.7f,
                           0.3f, -kUp, part);
    builder.Ellipsoid(glm::vec3(0.0f, 0.02f, 0.006f),
                      glm::vec3(0.036f, 0.022f, front ? 0.042f : 0.054f), 14, 8,
                      glm::vec4(kSkinColor, 0.0f), SkinnedModel::kFur, part);
    builder.AddDigits({.base = glm::vec3(0.0f, 0.018f, front ? 0.034f : 0.044f),
                       .count = 5,
                       .width = 0.048f,
                       .spread = 0.8f,
                       .length = 0.03f,
                       .thickness = 0.0085f,
                       .claw = 0.018f,
                       .color = kSkinColor,
                       .claw_color = kClawColor},
                      part);
  }
  return model;
}

}  // namespace bibo::scene
