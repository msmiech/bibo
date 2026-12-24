#include "SquirrelModel.hpp"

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
// neck), the short muzzle forward and a bit down
const glm::vec3 kNeck(0.0f, 0.195f, 0.14f);
const glm::vec3 kHeadCenter(0.0f, 0.025f, 0.045f);
const glm::vec3 kHeadRadii(0.052f, 0.05f, 0.06f);
const glm::vec3 kMuzzle = glm::normalize(glm::vec3(0.0f, -0.25f, 1.0f));
const glm::vec3 kEyeDirection = glm::normalize(glm::vec3(0.72f, 0.3f, 0.62f));
const glm::vec3 kEarDirection = glm::normalize(glm::vec3(0.5f, 0.85f, -0.1f));
const float kEyeRadius = 0.0165f;

// Colors (linear)
const glm::vec3 kRedColor(0.25f, 0.085f, 0.03f);
const glm::vec3 kBackColor(0.17f, 0.058f, 0.022f);
const glm::vec3 kBellyColor(0.62f, 0.56f, 0.47f);
const glm::vec3 kTailColor(0.24f, 0.072f, 0.022f);
const glm::vec3 kTailTipColor(0.13f, 0.04f, 0.015f);
const glm::vec3 kFlankColor(0.33f, 0.13f, 0.045f);
const glm::vec3 kTeethColor(0.55f, 0.27f, 0.06f);
const glm::vec3 kNutColor(0.24f, 0.11f, 0.04f);
const glm::vec3 kNutCapColor(0.42f, 0.3f, 0.17f);
const glm::vec3 kPawColor(0.1f, 0.045f, 0.03f);
const glm::vec3 kNoseColor(0.03f, 0.015f, 0.012f);
const glm::vec3 kClawColor(0.05f, 0.035f, 0.025f);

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

}  // namespace

const QuadrupedSkeleton& SquirrelModel::Skeleton() {
  static const QuadrupedSkeleton kSkeleton = {
      .hips = glm::vec3(0.0f, 0.13f, -0.1f),
      .chest = glm::vec3(0.0f, 0.165f, 0.0f),
      .neck = kNeck,
      .jaw = kNeck + glm::vec3(0.0f, 0.0f, 0.05f),
      .eye = kNeck + HeadPoint(kEyeDirection) - kEyeDirection * 0.008f,
      .ear = kNeck + HeadPoint(kEarDirection),
      .tail = {glm::vec3(0.0f, 0.16f, -0.16f), glm::vec3(0.0f, 0.27f, -0.255f),
               glm::vec3(0.0f, 0.42f, -0.24f)},
      .shoulder = glm::vec3(0.04f, 0.15f, 0.095f),
      .elbow = glm::vec3(0.05f, 0.09f, 0.055f),
      .wrist = glm::vec3(0.043f, 0.028f, 0.095f),
      .hip = glm::vec3(0.048f, 0.145f, -0.095f),
      .knee = glm::vec3(0.066f, 0.085f, -0.04f),
      .ankle = glm::vec3(0.06f, 0.03f, -0.115f)};
  return kSkeleton;
}

SquirrelModel SquirrelModel::Build() {
  using LoftPoint = FurryModelBuilder::LoftPoint;
  using LoftLook = FurryModelBuilder::LoftLook;
  SquirrelModel model;
  const QuadrupedSkeleton& skeleton = Skeleton();
  model.joints = skeleton.Joints();
  model.joints.push_back(glm::vec3(0.0f));  // the nut
  FurryModelBuilder builder(model);

  // Body from the rump to the neck, with round haunches: red-brown, darker
  // along the back, the belly and the chest are white
  builder.Loft({{{0.0f, 0.145f, -0.165f}, 0.035f, 0.036f, 0.034f},
                {{0.0f, 0.15f, -0.115f}, 0.064f, 0.07f, 0.06f},
                {{0.0f, 0.16f, -0.045f}, 0.069f, 0.078f, 0.064f},
                {{0.0f, 0.163f, 0.035f}, 0.059f, 0.066f, 0.06f},
                {{0.0f, 0.17f, 0.095f}, 0.052f, 0.054f, 0.058f},
                {{0.0f, 0.193f, 0.14f}, 0.041f, 0.042f, 0.046f},
                {{0.0f, 0.215f, 0.175f}, 0.034f, 0.032f, 0.034f}},
               {{kBody, 0.0f}, {kChest, 2.5f, 1.3f}, {kHead, 5.1f, 0.8f}}, 26,
               4, [](const LoftPoint& point) {
                 float belly = glm::smoothstep(-0.35f, -0.75f, point.around.y);
                 // The white reaches up to the chin
                 belly = std::max(
                     belly, glm::smoothstep(3.4f, 4.6f, point.t) *
                                glm::smoothstep(0.1f, -0.4f, point.around.y));
                 float back = glm::smoothstep(0.55f, 0.95f, point.around.y);
                 glm::vec3 flank =
                     glm::mix(kRedColor, kFlankColor,
                              glm::smoothstep(0.3f, -0.3f, point.around.y));
                 glm::vec3 color = glm::mix(glm::mix(flank, kBackColor, back),
                                            kBellyColor, belly);
                 return LoftLook{glm::vec4(color, 0.24f),
                                 kBackwards - 0.3f * kUp, 0.15f};
               });

  // Head: red with a white chin and white rings around the eyes
  std::size_t first_head_triangle =
      builder.Sphere(32, 24, [&](glm::vec3 direction) {
        float white = glm::smoothstep(-0.2f, -0.65f, direction.y) *
                      glm::smoothstep(-0.3f, 0.3f, direction.z);
        glm::vec3 side(std::abs(direction.x), direction.y, direction.z);
        float ring =
            glm::smoothstep(0.9f, 0.935f, glm::dot(side, kEyeDirection));
        float muzzle =
            glm::smoothstep(0.8f, 1.0f, glm::dot(direction, kMuzzle));
        glm::vec3 color =
            glm::mix(kRedColor, kBellyColor, std::max(white, 0.75f * ring));
        float length = glm::mix(0.17f, 0.06f, std::max(muzzle, ring));
        return builder.Add(HeadPoint(direction), direction,
                           glm::vec4(color, length), SkinnedModel::kFur, kHead);
      });
  std::size_t last_head_triangle = builder.TriangleCount();
  builder.SmoothNormals(first_head_triangle, last_head_triangle);
  builder.GrowFur(first_head_triangle, last_head_triangle);
  builder.CombFur(first_head_triangle, last_head_triangle,
                  kBackwards - 0.3f * kUp);

  // A small dark nose at the tip of the muzzle
  glm::vec3 nose_direction = glm::normalize(glm::vec3(0.0f, -0.15f, 1.0f));
  builder.Ellipsoid(HeadPoint(nose_direction) - nose_direction * 0.003f,
                    glm::vec3(0.011f, 0.009f, 0.009f), 10, 6,
                    glm::vec4(kNoseColor, 0.0f), SkinnedModel::kNose, kHead);
  // The small lower jaw with the two gnawing teeth in front of it
  glm::vec3 chin =
      kNeck + HeadPoint(glm::normalize(glm::vec3(0.0f, -0.6f, 0.8f)));
  builder.FurryEllipsoid(chin + glm::vec3(0.0f, 0.0f, -0.004f) - skeleton.jaw,
                         glm::vec3(0.017f, 0.01f, 0.021f), kBellyColor, 0.06f,
                         kBackwards - 0.5f * kUp, kJaw);
  for (float side : {1.0f, -1.0f}) {
    builder.Ellipsoid(chin + glm::vec3(0.003f * side, 0.007f, 0.012f) - kNeck,
                      glm::vec3(0.0028f, 0.007f, 0.002f), 6, 4,
                      glm::vec4(kTeethColor, 0.0f), SkinnedModel::kTeeth,
                      kHead);
  }

  for (int side = 0; side < 2; ++side) {
    const float sign = side == 0 ? 1.0f : -1.0f;
    // Large dark eyes on the sides of the head
    builder.Eye(glm::vec3(0.0f),
                glm::normalize(glm::vec3(0.75f * sign, 0.1f, 0.65f)),
                kEyeRadius, kEyeLeft + side);

    // Ears with long tufts that point up
    std::size_t first = builder.Sphere(10, 10, [&](glm::vec3 d) {
      // Narrower towards the tip, a hollow in front
      glm::vec3 radii(0.02f * (1.0f - 0.6f * glm::smoothstep(-0.2f, 1.0f, d.y)),
                      0.04f, d.z > 0.0f ? 0.005f : 0.011f);
      glm::vec3 normal = glm::normalize(d / radii);
      // The tuft: longer fur towards the tip
      float tuft = glm::smoothstep(-0.2f, 0.9f, d.y);
      return builder.Add(glm::vec3(0.0f, 0.025f, 0.0f) + d * radii, normal,
                         glm::vec4(glm::mix(kRedColor, kBackColor, tuft),
                                   glm::mix(0.1f, 0.42f, tuft)),
                         SkinnedModel::kFur, kEarLeft + side, false,
                         FurryModelBuilder::CombAlong(normal, kUp));
    });
    builder.GrowFur(first, builder.TriangleCount());
  }

  // Short front legs with little hands, strong hind legs with long feet
  PawShape hand{.length = 0.018f,
                .width = 0.0105f,
                .height = 0.013f,
                .heel = 0.004f,
                .color = kPawColor,
                .fur = 0.05f,
                .toes = {.count = 4,
                         .spread = 0.9f,
                         .length = 0.014f,
                         .thickness = 0.0032f,
                         .claw = 0.007f,
                         .color = kPawColor,
                         .claw_color = kClawColor}};
  PawShape foot = hand;
  foot.length = 0.058f;
  foot.width = 0.0135f;
  foot.height = 0.017f;
  foot.heel = 0.008f;
  foot.toes.count = 5;
  foot.toes.length = 0.018f;
  for (int leg = 0; leg < kLegCount; ++leg) {
    bool front = leg < 2;
    LegShape shape;
    shape.upper_color = glm::mix(kRedColor, kFlankColor, 0.5f);
    shape.lower_color = glm::mix(kRedColor, kPawColor, 0.4f);
    shape.upper_fur = 0.18f;
    shape.lower_fur = 0.08f;
    if (front) {
      shape.root = 0.026f;
      shape.thigh = 0.022f;
      shape.knee = 0.0155f;
      shape.shin = 0.0125f;
      shape.ankle = 0.0095f;
    } else {
      shape.root = 0.045f;
      shape.thigh = 0.05f;
      shape.knee = 0.027f;
      shape.shin = 0.017f;
      shape.ankle = 0.0115f;
    }
    AddLeg(builder, skeleton, leg, shape, front ? hand : foot);
  }

  // The bushy tail: thin at the root, up behind the back and the tip curls
  // backwards, with long fur that stands off to all sides, darker at the tip
  builder.Loft({{{0.0f, 0.15f, -0.125f}, 0.012f, 0.012f, 0.012f},
                {{0.0f, 0.165f, -0.175f}, 0.015f, 0.014f, 0.014f},
                {{0.0f, 0.225f, -0.24f}, 0.031f, 0.026f, 0.026f},
                {{0.0f, 0.335f, -0.262f}, 0.043f, 0.034f, 0.034f},
                {{0.0f, 0.445f, -0.23f}, 0.042f, 0.034f, 0.034f},
                {{0.0f, 0.515f, -0.235f}, 0.033f, 0.029f, 0.029f},
                {{0.0f, 0.53f, -0.285f}, 0.015f, 0.014f, 0.014f}},
               {{kBody, 0.0f},
                {kTail, 0.8f, 0.5f},
                {kTailMiddle, 2.4f, 0.9f},
                {kTailTip, 3.8f, 0.9f}},
               14, 4, [](const LoftPoint& point) {
                 glm::vec3 color =
                     glm::mix(kTailColor, kTailTipColor,
                              glm::smoothstep(3.6f, 6.0f, point.t));
                 // The hairs at the sides are lighter, the light shines through
                 // them
                 color *= 1.0f + 0.25f * point.around.x * point.around.x;
                 float length =
                     glm::mix(0.6f, 1.0f, glm::smoothstep(0.0f, 1.8f, point.t));
                 return LoftLook{glm::vec4(color, length), point.along, 1.1f};
               });

  // A hazelnut
  builder.Sphere(12, 10, [&](glm::vec3 d) {
    const glm::vec3 radii(0.0125f, 0.015f, 0.0125f);
    glm::vec3 color =
        glm::mix(kNutColor, kNutCapColor, glm::smoothstep(0.45f, 0.6f, d.y));
    return builder.Add(d * radii, glm::normalize(d / radii),
                       glm::vec4(color, 0.0f), SkinnedModel::kFur, kNut);
  });
  return model;
}

}  // namespace bibo::scene
