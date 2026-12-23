#include "BadgerModel.hpp"

#include <algorithm>
#include <cmath>

#include "../Util/Math.hpp"

namespace bibo::scene {

using math::kUp;
using resources::SkinnedModel;

namespace {
const glm::vec3 kBackwards(0.0f, 0.0f, -1.0f);
// The body around this point: broad and low, wider at the back
const glm::vec3 kBodyCenter(0.0f, 0.195f, -0.01f);
const glm::vec3 kBodyRadii(0.135f, 0.115f, 0.3f);
// The head around this point (in the space of the head, the origin is the
// neck): a long wedge, the snout forward and a bit down
const glm::vec3 kHeadCenter(0.0f, 0.0f, 0.07f);
const glm::vec3 kHeadRadii(0.075f, 0.065f, 0.1f);
const glm::vec3 kSnout = glm::normalize(glm::vec3(0.0f, -0.18f, 1.0f));
const float kEyeRadius = 0.012f;

// Colors (linear)
const glm::vec3 kGrayColor(0.2f, 0.195f, 0.185f);
const glm::vec3 kFlankColor(0.3f, 0.29f, 0.27f);
const glm::vec3 kBlackColor(0.014f, 0.013f, 0.012f);
const glm::vec3 kWhiteColor(0.72f, 0.7f, 0.66f);
const glm::vec3 kTailColor(0.42f, 0.4f, 0.36f);
const glm::vec3 kNoseColor(0.012f, 0.011f, 0.01f);
const glm::vec3 kClawColor(0.3f, 0.27f, 0.22f);

float BodyRadius(glm::vec3 direction) {
  // Wider at the back than at the shoulders (a wedge seen from above), flat
  // underneath
  float wedge = 1.0f - 0.22f * glm::smoothstep(-0.2f, 0.9f, direction.z);
  float radius =
      1.0f /
      glm::length(direction / (kBodyRadii * glm::vec3(wedge, 1.0f, 1.0f)));
  return radius - 0.012f * glm::smoothstep(0.5f, 1.0f, -direction.y);
}

float HeadRadius(glm::vec3 direction) {
  // Narrow towards the snout
  float taper = 1.0f - 0.5f * glm::smoothstep(0.1f, 0.95f, direction.z);
  float radius =
      1.0f /
      glm::length(direction / (kHeadRadii * glm::vec3(taper, taper, 1.0f)));
  float snout = glm::smoothstep(0.82f, 1.0f, glm::dot(direction, kSnout));
  return radius + 0.05f * std::pow(snout, 1.5f);
}

glm::vec3 HeadPoint(glm::vec3 direction) {
  return kHeadCenter + direction * HeadRadius(direction);
}

/**
 * How black the face is in a direction: the two stripes from the nose over the
 * eyes to the ears, wider towards the back
 */
float Stripe(glm::vec3 direction) {
  if (direction.y < -0.1f) {
    return 0.0f;
  }
  // Angle around the axis of the head, 0 on top
  float around = std::atan2(std::abs(direction.x), std::max(direction.y, 0.0f));
  float back = glm::smoothstep(1.0f, -0.6f, direction.z);
  float middle = glm::mix(0.5f, 0.85f, back),
        width = glm::mix(0.2f, 0.42f, back);
  return 1.0f - glm::smoothstep(0.6f * width, width, std::abs(around - middle));
}

/**
 * A short, strong leg hanging from its joint (the origin) to the ground, black,
 * with a broad paw and long claws
 */
void AddLeg(FurryModelBuilder& builder, glm::vec3 upper_radii, int part) {
  builder.FurryEllipsoid(glm::vec3(0.0f, -0.3f * kBadgerLeg, 0.0f), upper_radii,
                         kBlackColor, 0.5f, -kUp, part);
  builder.FurryEllipsoid(glm::vec3(0.0f, -0.68f * kBadgerLeg, 0.005f),
                         glm::vec3(0.036f, 0.3f * kBadgerLeg, 0.04f),
                         kBlackColor, 0.3f, -kUp, part);
  glm::vec3 paw(0.0f, -kBadgerLeg + 0.016f, 0.03f);
  builder.Ellipsoid(paw, glm::vec3(0.04f, 0.016f, 0.055f), 12, 8,
                    glm::vec4(kBlackColor, 0.0f), SkinnedModel::kFur, part);
  for (int claw = 0; claw < 5; ++claw) {
    float x = (static_cast<float>(claw) - 2.0f) * 0.015f;
    builder.Ellipsoid(paw + glm::vec3(x, -0.006f, 0.062f),
                      glm::vec3(0.005f, 0.005f, 0.022f), 6, 4,
                      glm::vec4(kClawColor, 0.0f), SkinnedModel::kClaw, part);
  }
}
}  // namespace

BadgerModel BadgerModel::Build() {
  BadgerModel model;
  FurryModelBuilder builder(model);

  // Body: silver-gray, lighter on the flanks, the belly and the chest are black
  std::size_t first_body_triangle =
      builder.Sphere(44, 32, [&](glm::vec3 direction) {
        float belly = glm::smoothstep(-0.3f, -0.65f, direction.y);
        float flank = glm::smoothstep(0.5f, 0.0f, direction.y) * (1.0f - belly);
        glm::vec3 color = glm::mix(glm::mix(kGrayColor, kFlankColor, flank),
                                   kBlackColor, belly);
        return builder.Add(kBodyCenter + direction * BodyRadius(direction),
                           direction,
                           glm::vec4(color, glm::mix(0.85f, 0.6f, belly)),
                           SkinnedModel::kFur, kBody);
      });
  std::size_t last_body_triangle = builder.TriangleCount();
  builder.SmoothNormals(first_body_triangle, last_body_triangle);
  builder.GrowFur(first_body_triangle, last_body_triangle);

  // Head: white with the two black stripes, black under the chin
  std::size_t first_head_triangle =
      builder.Sphere(40, 30, [&](glm::vec3 direction) {
        float chin = glm::smoothstep(-0.35f, -0.7f, direction.y);
        glm::vec3 color = glm::mix(kWhiteColor, kBlackColor,
                                   std::max(Stripe(direction), chin));
        float snout = glm::smoothstep(0.8f, 1.0f, glm::dot(direction, kSnout));
        return builder.Add(HeadPoint(direction), direction,
                           glm::vec4(color, glm::mix(0.4f, 0.12f, snout)),
                           SkinnedModel::kFur, kHead);
      });
  std::size_t last_head_triangle = builder.TriangleCount();
  builder.SmoothNormals(first_head_triangle, last_head_triangle);
  builder.GrowFur(first_head_triangle, last_head_triangle);
  // The fur follows the smoothed normals: backwards and down the flanks
  for (std::size_t v = 0; v < model.positions.size(); ++v) {
    model.combs[v] = FurryModelBuilder::CombAlong(
        model.normals[v], model.parts[v] == kBody ? kBackwards - 0.5f * kUp
                                                  : kBackwards - 0.2f * kUp);
  }

  // The black nose at the tip of the snout
  glm::vec3 nose_direction = glm::normalize(glm::vec3(0.0f, -0.12f, 1.0f));
  builder.Ellipsoid(HeadPoint(nose_direction) - nose_direction * 0.004f,
                    glm::vec3(0.02f, 0.015f, 0.015f), 12, 8,
                    glm::vec4(kNoseColor, 0.0f), SkinnedModel::kNose, kHead);

  for (float side : {1.0f, -1.0f}) {
    // Small dark eyes in the stripes
    glm::vec3 eye = glm::normalize(glm::vec3(0.5f * side, 0.48f, 0.72f));
    builder.Eye(HeadPoint(eye) - eye * 0.006f,
                glm::normalize(glm::vec3(0.4f * side, 0.1f, 0.9f)), kEyeRadius,
                kHead);

    // Small round ears where the stripes end, black with white tips
    glm::vec3 ear_direction =
        glm::normalize(glm::vec3(0.72f * side, 0.62f, -0.3f));
    glm::vec3 ear = HeadPoint(ear_direction);
    std::size_t first = builder.Sphere(12, 8, [&](glm::vec3 d) {
      const glm::vec3 radii(0.026f, 0.028f, 0.012f);
      glm::vec3 normal = glm::normalize(d / radii);
      glm::vec3 color =
          glm::mix(kBlackColor, kWhiteColor, glm::smoothstep(0.3f, 0.8f, d.y));
      return builder.Add(ear + glm::vec3(0.0f, 0.012f, 0.0f) + d * radii,
                         normal, glm::vec4(color, 0.15f), SkinnedModel::kFur,
                         kHead, false,
                         FurryModelBuilder::CombAlong(normal, kUp));
    });
    builder.GrowFur(first, builder.TriangleCount());
  }

  // Legs (in the space of their joints): the hind legs have thicker thighs
  for (int part : {kFrontLeft, kFrontRight}) {
    AddLeg(builder, glm::vec3(0.05f, 0.075f, 0.055f), part);
  }
  for (int part : {kHindLeft, kHindRight}) {
    AddLeg(builder, glm::vec3(0.058f, 0.085f, 0.07f), part);
  }

  // The short, pale tail (in the space of the tail, it reaches into the body)
  builder.FurryEllipsoid(glm::vec3(0.0f, -0.025f, -0.05f),
                         glm::vec3(0.035f, 0.032f, 0.085f), kTailColor, 0.8f,
                         kBackwards - 0.3f * kUp, kTail);
  return model;
}

}  // namespace bibo::scene
