#include "RaccoonModel.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "../Util/Math.hpp"
#include "QuadrupedModel.hpp"

namespace bibo::scene {

using math::kUp;
using resources::SkinnedModel;

namespace {
const glm::vec3 kBackwards(0.0f, 0.0f, -1.0f);
const glm::vec3 kNeck(0.0f, 0.37f, 0.25f);
// The head around this point (in the space of the head, the origin is the
// neck), the pointed muzzle forward and a bit down
const glm::vec3 kHeadCenter(0.0f, 0.04f, 0.08f);
const glm::vec3 kHeadRadii(0.11f, 0.09f, 0.1f);
const glm::vec3 kMuzzle = glm::normalize(glm::vec3(0.0f, -0.2f, 1.0f));
// Under the muzzle the head has a hollow for the lower jaw
const glm::vec3 kChin = glm::normalize(glm::vec3(0.0f, -0.75f, 0.66f));
const glm::vec3 kEarDirection = glm::normalize(glm::vec3(0.6f, 0.75f, -0.15f));
const float kEyeRadius = 0.0225f;

// Colors (linear)
const glm::vec3 kBackColor(0.085f, 0.08f, 0.075f);
const glm::vec3 kBellyColor(0.2f, 0.19f, 0.17f);
const glm::vec3 kHeadColor(0.17f, 0.165f, 0.155f);
const glm::vec3 kWhiteColor(0.62f, 0.6f, 0.57f);
const glm::vec3 kMaskColor(0.018f, 0.016f, 0.015f);
const glm::vec3 kLegColor(0.04f, 0.037f, 0.035f);
const glm::vec3 kPawColor(0.03f, 0.026f, 0.025f);  // bare black paws
const glm::vec3 kTailLight(0.26f, 0.23f, 0.19f);
const glm::vec3 kTailDark(0.025f, 0.022f, 0.02f);
const glm::vec3 kNoseColor(0.012f, 0.011f, 0.01f);
const glm::vec3 kTeethColor(0.75f, 0.72f, 0.64f);
const glm::vec3 kMouthColor(0.1f, 0.02f, 0.02f);
const glm::vec3 kTongueColor(0.45f, 0.13f, 0.13f);
const glm::vec3 kClawColor(0.035f, 0.03f, 0.025f);

float HeadRadius(glm::vec3 direction) {
  // Broad cheeks, the muzzle is narrow and pointed
  float taper = 1.0f - 0.35f * glm::smoothstep(0.2f, 0.95f, direction.z);
  float radius =
      1.0f /
      glm::length(
          direction /
          (kHeadRadii *
           glm::vec3(taper * (1.0f + 0.12f * glm::smoothstep(0.6f, -0.2f,
                                                             direction.z)),
                     taper, 1.0f)));
  float muzzle = glm::smoothstep(0.75f, 1.0f, glm::dot(direction, kMuzzle));
  float chin = glm::smoothstep(0.88f, 0.98f, glm::dot(direction, kChin));
  return radius + 0.085f * std::pow(muzzle, 1.6f) - 0.022f * chin;
}

glm::vec3 HeadPoint(glm::vec3 direction) {
  return kHeadCenter + direction * HeadRadius(direction);
}

glm::vec3 EyeDirection(bool left) {
  return glm::normalize(glm::vec3(0.45f * (left ? 1.0f : -1.0f), 0.3f, 0.84f));
}

}  // namespace

const QuadrupedSkeleton& RaccoonModel::Skeleton() {
  static const QuadrupedSkeleton kSkeleton = {
      .hips = glm::vec3(0.0f, 0.3f, -0.12f),
      .chest = glm::vec3(0.0f, 0.34f, 0.0f),
      .neck = kNeck,
      .jaw = kNeck + glm::vec3(0.0f, 0.0f, 0.1f),
      .eye = kNeck + HeadPoint(EyeDirection(true)) - EyeDirection(true) * 0.01f,
      .ear = kNeck + HeadPoint(kEarDirection),
      .tail = {glm::vec3(0.0f, 0.36f, -0.23f), glm::vec3(0.0f, 0.335f, -0.36f),
               glm::vec3(0.0f, 0.315f, -0.49f)},
      .shoulder = glm::vec3(0.08f, 0.31f, 0.16f),
      .elbow = glm::vec3(0.1f, 0.18f, 0.095f),
      .wrist = glm::vec3(0.085f, 0.045f, 0.165f),
      .hip = glm::vec3(0.08f, 0.32f, -0.12f),
      .knee = glm::vec3(0.115f, 0.185f, -0.04f),
      .ankle = glm::vec3(0.095f, 0.05f, -0.15f)};
  return kSkeleton;
}

RaccoonModel RaccoonModel::Build(float girth) {
  using LoftPoint = FurryModelBuilder::LoftPoint;
  using LoftLook = FurryModelBuilder::LoftLook;
  RaccoonModel model;
  const QuadrupedSkeleton& skeleton = Skeleton();
  model.joints = skeleton.Joints();
  FurryModelBuilder builder(model);

  // Body from the rump to the neck, higher at the hips: thick gray fur, darker
  // on the back, lighter on the belly. A well fed belly hangs down and bulges
  // to the sides.
  std::vector<FurryModelBuilder::Ring> rings = {
      {{0.0f, 0.325f, -0.245f}, 0.06f, 0.06f, 0.06f},
      {{0.0f, 0.335f, -0.18f}, 0.128f, 0.122f, 0.115f},
      {{0.0f, 0.335f, -0.07f}, 0.153f, 0.15f, 0.14f},
      {{0.0f, 0.33f, 0.05f}, 0.15f, 0.135f, 0.14f},
      {{0.0f, 0.327f, 0.15f}, 0.125f, 0.115f, 0.12f},
      {{0.0f, 0.348f, 0.22f}, 0.085f, 0.08f, 0.088f},
      {{0.0f, 0.378f, 0.28f}, 0.066f, 0.06f, 0.062f}};
  const float fat = girth - 1.0f;
  const float bulge[] = {0.3f, 0.8f, 1.0f, 1.0f, 0.75f, 0.35f, 0.1f};
  for (std::size_t i = 0; i < rings.size(); ++i) {
    rings[i].side *= 1.0f + 0.95f * fat * bulge[i];
    rings[i].inner *= 1.0f + 0.75f * fat * bulge[i];
    rings[i].outer *= 1.0f + 0.2f * fat * bulge[i];
  }
  builder.Loft(
      rings, {{kBody, 0.0f}, {kChest, 2.58f, 1.3f}, {kHead, 5.4f, 0.8f}}, 36, 5,
      [](const LoftPoint& point) {
        float belly = glm::smoothstep(0.1f, -0.7f, point.around.y);
        return LoftLook{glm::vec4(glm::mix(kBackColor, kBellyColor, belly),
                                  glm::mix(0.9f, 0.7f, belly)),
                        kBackwards - 0.4f * kUp, 0.15f};
      });

  // Head: the black mask around the eyes and a dark stripe down the nose, white
  // brows and white sides of the muzzle
  std::size_t first_head_triangle =
      builder.Sphere(44, 32, [&](glm::vec3 direction) {
        float white = 0.0f, mask = 0.0f;
        for (float side : {1.0f, -1.0f}) {
          mask = std::max(
              mask,
              glm::smoothstep(0.8f, 0.92f,
                              glm::dot(direction, EyeDirection(side > 0.0f))));
          white = std::max(
              white,
              glm::smoothstep(
                  0.86f, 0.95f,
                  glm::dot(direction, glm::normalize(glm::vec3(
                                          0.38f * side, 0.62f, 0.69f)))));
          white = std::max(
              white,
              glm::smoothstep(
                  0.84f, 0.94f,
                  glm::dot(direction, glm::normalize(glm::vec3(
                                          0.42f * side, -0.3f, 0.86f)))));
        }
        mask = std::max(
            mask, 0.7f * glm::smoothstep(
                             0.95f, 0.99f,
                             glm::dot(direction, glm::normalize(glm::vec3(
                                                     0.0f, 0.2f, 1.0f)))));
        glm::vec3 color = glm::mix(glm::mix(kHeadColor, kWhiteColor, white),
                                   kMaskColor, mask);
        float muzzle =
            glm::smoothstep(0.8f, 1.0f, glm::dot(direction, kMuzzle));
        return builder.Add(HeadPoint(direction), direction,
                           glm::vec4(color, glm::mix(0.55f, 0.2f, muzzle)),
                           SkinnedModel::kFur, kHead);
      });
  std::size_t last_head_triangle = builder.TriangleCount();
  builder.SmoothNormals(first_head_triangle, last_head_triangle);
  builder.GrowFur(first_head_triangle, last_head_triangle);
  builder.CombFur(first_head_triangle, last_head_triangle,
                  kBackwards - 0.2f * kUp);

  // Black nose at the tip of the muzzle, the mouth in the hollow under it
  glm::vec3 nose_direction = glm::normalize(glm::vec3(0.0f, -0.08f, 1.0f));
  builder.Ellipsoid(HeadPoint(nose_direction) - nose_direction * 0.004f,
                    glm::vec3(0.024f, 0.017f, 0.018f), 12, 8,
                    glm::vec4(kNoseColor, 0.0f), SkinnedModel::kNose, kHead);
  glm::vec3 hollow = HeadPoint(kChin);
  builder.Ellipsoid(hollow + glm::vec3(0.0f, 0.004f, 0.01f),
                    glm::vec3(0.035f, 0.016f, 0.045f), 12, 8,
                    glm::vec4(kMouthColor, 0.0f), SkinnedModel::kMouth, kHead);

  for (int side = 0; side < 2; ++side) {
    const float sign = side == 0 ? 1.0f : -1.0f;
    // Dark shiny eyes in the mask
    builder.Eye(glm::vec3(0.0f),
                glm::normalize(glm::vec3(0.3f * sign, 0.05f, 0.95f)),
                kEyeRadius, kEyeLeft + side);

    // Pointed ears, dark inside with white rims
    std::size_t first = builder.Sphere(12, 10, [&](glm::vec3 d) {
      // Narrower towards the tip
      glm::vec3 radii(
          0.042f * (1.0f - 0.45f * glm::smoothstep(-0.2f, 1.0f, d.y)), 0.055f,
          d.z > 0.0f ? 0.007f : 0.016f);
      float rim = glm::smoothstep(0.6f, 0.9f, glm::length(glm::vec2(d.x, d.y)));
      glm::vec3 color =
          glm::mix(glm::mix(kBackColor, kMaskColor, 0.5f), kWhiteColor, rim);
      glm::vec3 normal = glm::normalize(d / radii);
      return builder.Add(glm::vec3(0.0f, 0.025f, 0.0f) + d * radii, normal,
                         glm::vec4(color, 0.25f), SkinnedModel::kFur,
                         kEarLeft + side, false,
                         FurryModelBuilder::CombAlong(normal, kUp));
    });
    builder.GrowFur(first, builder.TriangleCount());
  }

  // Lower jaw: fills the hollow under the muzzle (white like the muzzle), the
  // tongue and small teeth on it
  glm::vec3 chin_center = hollow + glm::vec3(0.0f, -0.003f, -0.004f) -
                          (skeleton.jaw - skeleton.neck);
  builder.FurryEllipsoid(chin_center, glm::vec3(0.048f, 0.026f, 0.058f),
                         kWhiteColor * 0.8f, 0.3f, kBackwards - kUp, kJaw);
  builder.Ellipsoid(chin_center + glm::vec3(0.0f, 0.02f, 0.0f),
                    glm::vec3(0.028f, 0.01f, 0.038f), 10, 6,
                    glm::vec4(kTongueColor, 0.0f), SkinnedModel::kTongue, kJaw);
  for (float side : {1.0f, -1.0f}) {
    builder.Ellipsoid(chin_center + glm::vec3(0.014f * side, 0.024f, 0.042f),
                      glm::vec3(0.005f, 0.01f, 0.005f), 6, 4,
                      glm::vec4(kTeethColor, 0.0f), SkinnedModel::kTeeth, kJaw);
  }

  // Slim legs, dark below, with black hand-like paws; the hind legs have
  // thicker thighs and longer feet
  PawShape hand{.length = 0.035f,
                .width = 0.026f,
                .height = 0.03f,
                .heel = 0.012f,
                .color = kPawColor,
                .fur = 0.12f,
                .toes = {.count = 5,
                         .spread = 1.1f,
                         .length = 0.042f,
                         .thickness = 0.0078f,
                         .claw = 0.012f,
                         .color = kPawColor,
                         .claw_color = kClawColor}};
  PawShape foot = hand;
  foot.length = 0.075f;
  foot.width = 0.031f;
  foot.height = 0.036f;
  foot.heel = 0.02f;
  foot.toes.length = 0.034f;
  foot.toes.spread = 0.9f;
  for (int leg = 0; leg < kLegCount; ++leg) {
    bool front = leg < 2;
    float thick = front ? 1.0f : std::sqrt(girth);
    LegShape shape{.root = (front ? 0.062f : 0.082f) * thick,
                   .thigh = (front ? 0.055f : 0.085f) * thick,
                   .knee = front ? 0.04f : 0.05f * thick,
                   .shin = front ? 0.033f : 0.037f,
                   .ankle = front ? 0.025f : 0.028f,
                   .upper_color = glm::mix(kBackColor, kLegColor, 0.3f),
                   .lower_color = kLegColor,
                   .upper_fur = 0.6f,
                   .lower_fur = 0.3f};
    AddLeg(builder, skeleton, leg, shape, front ? hand : foot);
  }

  // The bushy tail with dark rings and a dark tip
  builder.Loft(
      {{{0.0f, 0.36f, -0.18f}, 0.045f, 0.045f, 0.045f},
       {{0.0f, 0.355f, -0.27f}, 0.052f, 0.052f, 0.052f},
       {{0.0f, 0.335f, -0.37f}, 0.063f, 0.06f, 0.06f},
       {{0.0f, 0.318f, -0.48f}, 0.062f, 0.058f, 0.058f},
       {{0.0f, 0.312f, -0.57f}, 0.046f, 0.043f, 0.043f},
       {{0.0f, 0.312f, -0.62f}, 0.022f, 0.02f, 0.02f}},
      {{kBody, 0.0f},
       {kTail, 0.6f, 0.5f},
       {kTailMiddle, 1.9f, 0.7f},
       {kTailTip, 3.1f, 0.7f}},
      18, 6, [](const LoftPoint& point) {
        float ring = 0.5f + 0.5f * std::sin((point.position.z + 0.015f) *
                                            math::kTau / 0.085f);
        float dark =
            std::max(glm::smoothstep(0.35f, 0.65f, ring),
                     glm::smoothstep(-0.57f, -0.61f, point.position.z));
        return LoftLook{glm::vec4(glm::mix(kTailLight, kTailDark, dark), 1.0f),
                        point.along, 0.25f};
      });
  return model;
}

}  // namespace bibo::scene
