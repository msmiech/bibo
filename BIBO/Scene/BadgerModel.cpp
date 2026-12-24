#include "BadgerModel.hpp"

#include <algorithm>
#include <cmath>

#include "../Util/Math.hpp"
#include "QuadrupedModel.hpp"

namespace bibo::scene {

using math::kUp;
using resources::SkinnedModel;

namespace {
const glm::vec3 kBackwards(0.0f, 0.0f, -1.0f);
// The head around this point (in the space of the head, the origin is the
// neck): a long wedge, the snout forward and a bit down
const glm::vec3 kHeadCenter(0.0f, 0.0f, 0.07f);
const glm::vec3 kHeadRadii(0.075f, 0.065f, 0.1f);
const glm::vec3 kSnout = glm::normalize(glm::vec3(0.0f, -0.18f, 1.0f));
const glm::vec3 kNeck(0.0f, 0.2f, 0.25f);
const glm::vec3 kEyeDirection = glm::normalize(glm::vec3(0.5f, 0.48f, 0.72f));
const glm::vec3 kEarDirection = glm::normalize(glm::vec3(0.72f, 0.62f, -0.3f));
const float kEyeRadius = 0.0125f;

// Colors (linear)
const glm::vec3 kGrayColor(0.2f, 0.195f, 0.185f);
const glm::vec3 kFlankColor(0.3f, 0.29f, 0.27f);
const glm::vec3 kBlackColor(0.014f, 0.013f, 0.012f);
const glm::vec3 kWhiteColor(0.72f, 0.7f, 0.66f);
const glm::vec3 kTailColor(0.42f, 0.4f, 0.36f);
const glm::vec3 kNoseColor(0.012f, 0.011f, 0.01f);
const glm::vec3 kMouthColor(0.12f, 0.03f, 0.03f);
const glm::vec3 kClawColor(0.3f, 0.27f, 0.22f);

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

}  // namespace

const QuadrupedSkeleton& BadgerModel::Skeleton() {
  static const QuadrupedSkeleton kSkeleton = {
      .hips = glm::vec3(0.0f, 0.18f, -0.17f),
      .chest = glm::vec3(0.0f, 0.2f, 0.0f),
      .neck = kNeck,
      .jaw = kNeck + glm::vec3(0.0f, -0.02f, 0.06f),
      .eye = kNeck + HeadPoint(kEyeDirection) - kEyeDirection * 0.006f,
      .ear = kNeck + HeadPoint(kEarDirection),
      .tail = {glm::vec3(0.0f, 0.21f, -0.28f), glm::vec3(0.0f, 0.2f, -0.34f),
               glm::vec3(0.0f, 0.185f, -0.4f)},
      .shoulder = glm::vec3(0.075f, 0.19f, 0.165f),
      .elbow = glm::vec3(0.1f, 0.115f, 0.11f),
      .wrist = glm::vec3(0.09f, 0.035f, 0.165f),
      .hip = glm::vec3(0.08f, 0.195f, -0.17f),
      .knee = glm::vec3(0.108f, 0.11f, -0.11f),
      .ankle = glm::vec3(0.092f, 0.036f, -0.195f)};
  return kSkeleton;
}

BadgerModel BadgerModel::Build() {
  using LoftPoint = FurryModelBuilder::LoftPoint;
  using LoftLook = FurryModelBuilder::LoftLook;
  BadgerModel model;
  const QuadrupedSkeleton& skeleton = Skeleton();
  model.joints = skeleton.Joints();
  FurryModelBuilder builder(model);

  // Body from the rump to the neck, a wedge that is widest at the hips:
  // silver-gray, lighter on the flanks, the belly and the chest are black
  builder.Loft({{{0.0f, 0.19f, -0.295f}, 0.062f, 0.055f, 0.055f},
                {{0.0f, 0.195f, -0.225f}, 0.122f, 0.1f, 0.1f},
                {{0.0f, 0.197f, -0.1f}, 0.14f, 0.117f, 0.112f},
                {{0.0f, 0.195f, 0.05f}, 0.128f, 0.112f, 0.108f},
                {{0.0f, 0.195f, 0.16f}, 0.108f, 0.1f, 0.1f},
                {{0.0f, 0.2f, 0.24f}, 0.082f, 0.08f, 0.08f},
                {{0.0f, 0.2f, 0.305f}, 0.06f, 0.055f, 0.058f}},
               {{kBody, 0.0f}, {kChest, 2.67f, 1.2f}, {kHead, 5.15f, 0.8f}}, 32,
               5, [](const LoftPoint& point) {
                 float belly = glm::smoothstep(-0.4f, -0.75f, point.around.y);
                 float flank = glm::smoothstep(0.6f, 0.0f, point.around.y) *
                               (1.0f - belly);
                 glm::vec3 color =
                     glm::mix(glm::mix(kGrayColor, kFlankColor, flank),
                              kBlackColor, belly);
                 // Short at the neck, long on the back and the flanks
                 float length =
                     glm::mix(0.85f, 0.6f, belly) *
                     glm::mix(1.0f, 0.6f, glm::smoothstep(4.0f, 6.0f, point.t));
                 return LoftLook{glm::vec4(color, length),
                                 kBackwards - 0.5f * kUp, 0.12f};
               });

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
  builder.CombFur(first_head_triangle, last_head_triangle,
                  kBackwards - 0.2f * kUp);

  // The black nose at the tip of the snout
  glm::vec3 nose_direction = glm::normalize(glm::vec3(0.0f, -0.12f, 1.0f));
  builder.Ellipsoid(HeadPoint(nose_direction) - nose_direction * 0.004f,
                    glm::vec3(0.02f, 0.015f, 0.015f), 12, 8,
                    glm::vec4(kNoseColor, 0.0f), SkinnedModel::kNose, kHead);
  // The lower jaw under the snout, the dark mouth between them
  glm::vec3 mouth =
      kNeck + HeadPoint(glm::normalize(glm::vec3(0.0f, -0.42f, 0.91f)));
  builder.Ellipsoid(mouth + glm::vec3(0.0f, 0.004f, -0.02f) - kNeck,
                    glm::vec3(0.022f, 0.009f, 0.034f), 10, 6,
                    glm::vec4(kMouthColor, 0.0f), SkinnedModel::kMouth, kHead);
  builder.FurryEllipsoid(
      mouth + glm::vec3(0.0f, -0.006f, -0.022f) - skeleton.jaw,
      glm::vec3(0.027f, 0.013f, 0.04f), kWhiteColor * 0.8f, 0.12f,
      kBackwards - 0.5f * kUp, kJaw);

  for (int side = 0; side < 2; ++side) {
    const float sign = side == 0 ? 1.0f : -1.0f;
    // Small dark eyes in the stripes
    builder.Eye(glm::vec3(0.0f),
                glm::normalize(glm::vec3(0.4f * sign, 0.1f, 0.9f)), kEyeRadius,
                kEyeLeft + side);

    // Small round ears where the stripes end, black with white tips
    std::size_t first = builder.Sphere(12, 8, [&](glm::vec3 d) {
      const glm::vec3 radii(0.026f, 0.028f, d.z > 0.0f ? 0.006f : 0.012f);
      glm::vec3 normal = glm::normalize(d / radii);
      glm::vec3 color =
          glm::mix(kBlackColor, kWhiteColor, glm::smoothstep(0.3f, 0.8f, d.y));
      return builder.Add(glm::vec3(0.0f, 0.012f, 0.0f) + d * radii, normal,
                         glm::vec4(color, 0.15f), SkinnedModel::kFur,
                         kEarLeft + side, false,
                         FurryModelBuilder::CombAlong(normal, kUp));
    });
    builder.GrowFur(first, builder.TriangleCount());
  }

  // Short, strong black legs with broad paws, the front ones with long claws
  // for digging; the hind legs have thicker thighs
  PawShape paw{.length = 0.04f,
               .width = 0.034f,
               .height = 0.03f,
               .heel = 0.018f,
               .color = kBlackColor,
               .fur = 0.2f,
               .toes = {.count = 5,
                        .spread = 0.5f,
                        .length = 0.022f,
                        .thickness = 0.0095f,
                        .claw = 0.03f,
                        .color = kBlackColor,
                        .claw_color = kClawColor}};
  PawShape hind_paw = paw;
  hind_paw.length = 0.055f;
  hind_paw.toes.claw = 0.016f;
  for (int leg = 0; leg < kLegCount; ++leg) {
    bool front = leg < 2;
    LegShape shape{.root = front ? 0.052f : 0.062f,
                   .thigh = front ? 0.054f : 0.07f,
                   .knee = front ? 0.043f : 0.046f,
                   .shin = 0.036f,
                   .ankle = 0.029f,
                   .upper_color = kBlackColor,
                   .lower_color = kBlackColor,
                   .upper_fur = 0.5f,
                   .lower_fur = 0.28f};
    AddLeg(builder, skeleton, leg, shape, front ? paw : hind_paw);
  }

  // The short, pale tail
  builder.Loft({{{0.0f, 0.205f, -0.24f}, 0.035f, 0.032f, 0.032f},
                {{0.0f, 0.205f, -0.31f}, 0.036f, 0.032f, 0.032f},
                {{0.0f, 0.195f, -0.38f}, 0.03f, 0.026f, 0.026f},
                {{0.0f, 0.18f, -0.44f}, 0.014f, 0.013f, 0.013f}},
               {{kBody, 0.0f},
                {kTail, 0.5f, 0.4f},
                {kTailMiddle, 1.45f, 0.5f},
                {kTailTip, 2.3f, 0.5f}},
               12, 3, [](const LoftPoint& point) {
                 return LoftLook{glm::vec4(kTailColor, 0.8f),
                                 point.along - 0.3f * kUp, 0.3f};
               });
  return model;
}

}  // namespace bibo::scene
