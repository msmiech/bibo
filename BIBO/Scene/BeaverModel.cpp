#include "BeaverModel.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "../Util/Math.hpp"

namespace bibo::scene {

using math::kUp;
using math::SmoothMin;
using resources::SkinnedModel;

namespace {
const glm::vec3 kBackwards(0.0f, 0.0f, -1.0f);
// The body is a surface around this point: a pear, wide at the bottom where it
// sits, narrow at the neck
const glm::vec3 kBodyCenter(0.0f, 0.41f, -0.02f);
const glm::vec3 kBodyRadii(0.29f, 0.4f, 0.26f);
const float kSeatHeight = 0.02f;
// The head around this point (in the space of the head, the origin is the
// neck), the muzzle points forward and down
const glm::vec3 kHeadCenter(0.0f, 0.14f, 0.07f);
const glm::vec3 kHeadRadii(0.16f, 0.15f, 0.17f);
const glm::vec3 kMuzzle = glm::normalize(glm::vec3(0.0f, -0.35f, 1.0f));
// Under the muzzle the head has a hollow for the lower jaw, which fills it when
// the mouth is closed
const glm::vec3 kChin = glm::normalize(glm::vec3(0.0f, -0.8f, 0.6f));
// The haunches bulge out at the lower front of the body (left, the right one
// mirrored)
const glm::vec3 kHaunch = glm::normalize(glm::vec3(0.75f, -0.55f, 0.4f));

// Colors (linear)
const glm::vec3 kBackColor(0.12f, 0.062f, 0.03f);
const glm::vec3 kBellyColor(0.19f, 0.11f, 0.055f);
const glm::vec3 kHeadColor(0.14f, 0.075f, 0.036f);
const glm::vec3 kMuzzleColor(0.09f, 0.05f, 0.028f);
const glm::vec3 kSkinColor(0.055f, 0.034f, 0.024f);  // palms and soles
const glm::vec3 kTailColor(0.12f, 0.085f, 0.062f);
const glm::vec3 kNoseColor(0.015f, 0.012f, 0.011f);
const glm::vec3 kTeethColor(0.62f, 0.2f,
                            0.035f);  // the enamel of beaver teeth is orange
const glm::vec3 kMouthColor(0.1f, 0.018f, 0.015f);
const glm::vec3 kTongueColor(0.42f, 0.12f, 0.11f);
const glm::vec3 kClawColor(0.035f, 0.03f, 0.025f);
const glm::vec3 kBarkColor(0.17f, 0.1f, 0.05f);
const glm::vec3 kWoodColor(0.62f, 0.48f, 0.27f);

float BodyRadius(glm::vec3 direction) {
  // Wider at the bottom, narrower towards the neck, the belly bulges forward
  float width = 1.0f + 0.16f * glm::smoothstep(0.1f, -0.8f, direction.y) -
                0.3f * glm::smoothstep(0.25f, 0.95f, direction.y);
  float radius =
      1.0f /
      glm::length(direction / (kBodyRadii * glm::vec3(width, 1.0f, width)));
  radius += 0.05f * std::max(direction.z, 0.0f) *
            glm::smoothstep(0.5f, -0.3f, direction.y);
  // Haunches: the thighs of the hind legs it sits on
  glm::vec3 haunch(kHaunch.x * (direction.x < 0.0f ? -1.0f : 1.0f), kHaunch.y,
                   kHaunch.z);
  radius += 0.075f * glm::smoothstep(0.78f, 0.98f, glm::dot(direction, haunch));
  if (direction.y < 0.0f) {
    radius = SmoothMin(
        radius, (kBodyCenter.y - kSeatHeight) / std::max(-direction.y, 1e-3f),
        0.05f);
  }
  return radius;
}

glm::vec3 BodyPoint(glm::vec3 direction) {
  return kBodyCenter + direction * BodyRadius(direction);
}

float HeadRadius(glm::vec3 direction) {
  // The muzzle is narrower than the skull and blunt
  float taper = 1.0f - 0.3f * glm::smoothstep(0.3f, 0.95f, direction.z);
  float radius =
      1.0f /
      glm::length(direction / (kHeadRadii * glm::vec3(taper, taper, 1.0f)));
  float muzzle = glm::smoothstep(0.72f, 1.0f, glm::dot(direction, kMuzzle));
  float chin = glm::smoothstep(0.88f, 0.98f, glm::dot(direction, kChin));
  return radius + 0.085f * std::pow(muzzle, 1.2f) - 0.03f * chin;
}

glm::vec3 HeadPoint(glm::vec3 direction) {
  return kHeadCenter + direction * HeadRadius(direction);
}

const float kEyeRadius = 0.024f;

glm::vec3 EyeDirection(bool left) {
  return glm::normalize(glm::vec3(0.6f * (left ? 1.0f : -1.0f), 0.38f, 0.7f));
}

const glm::vec3 kEarDirection = glm::normalize(glm::vec3(0.72f, 0.6f, -0.2f));

/**
 * The upper half of the body follows the chest, with a smooth transition
 */
void BendBody(BeaverModel& model) {
  for (std::size_t v = 0; v < model.positions.size(); ++v) {
    if (model.parts[v] != BeaverModel::kBody) {
      continue;
    }
    float chest = glm::smoothstep(0.2f, 0.56f, model.positions[v].y);
    if (chest > 0.5f) {
      model.parts[v] = BeaverModel::kChest;
      model.positions[v] -= kBeaverChest;
      model.blend_parts[v] = BeaverModel::kBody;
      model.blend_weights[v] = 1.0f - chest;
    } else {
      model.blend_parts[v] = BeaverModel::kChest;
      model.blend_weights[v] = chest;
    }
  }
}
}  // namespace

glm::vec3 BeaverModel::EyeCenter(bool left) {
  return HeadPoint(EyeDirection(left)) - EyeDirection(left) * 0.012f;
}

glm::vec3 BeaverModel::EyeGaze(bool left) {
  return glm::normalize(glm::vec3(0.5f * (left ? 1.0f : -1.0f), 0.08f, 0.86f));
}

const std::array<glm::vec3, BeaverModel::kPartCount>& BeaverModel::Joints() {
  static const std::array<glm::vec3, kPartCount> kJoints = [] {
    const glm::vec3 mirror(-1.0f, 1.0f, 1.0f);
    std::array<glm::vec3, kPartCount> origins{};
    origins[kHead] = kBeaverNeck;
    origins[kJaw] = kBeaverNeck + kBeaverJaw;
    origins[kTail] = kBeaverTail;
    origins[kTailTip] = kBeaverTail + glm::vec3(0.0f, -0.005f, -0.17f);
    origins[kArmLeft] = kBeaverShoulder;
    origins[kForearmLeft] = kBeaverElbow;
    origins[kHandLeft] = kBeaverWrist;
    origins[kFootLeft] = kBeaverFoot;
    origins[kEarLeft] = kBeaverNeck + HeadPoint(kEarDirection);
    origins[kChest] = kBeaverChest;
    for (auto [left, right] :
         {std::pair{kArmLeft, kArmRight},
          std::pair{kForearmLeft, kForearmRight},
          std::pair{kHandLeft, kHandRight}, std::pair{kFootLeft, kFootRight},
          std::pair{kEarLeft, kEarRight}}) {
      origins[right] = origins[left] * mirror;
    }
    origins[kEyeLeft] = kBeaverNeck + EyeCenter(true);
    origins[kEyeRight] = kBeaverNeck + EyeCenter(false);
    return origins;
  }();
  return kJoints;
}

BeaverModel BeaverModel::Build() {
  BeaverModel model;
  model.joints.assign(Joints().begin(), Joints().end());
  FurryModelBuilder builder(model);

  // Body: thick fur, darker on the back, lighter on the belly, combed down
  std::size_t first_body_triangle =
      builder.Sphere(56, 40, [&](glm::vec3 direction) {
        float belly = glm::smoothstep(-0.1f, 0.6f, direction.z) *
                      glm::smoothstep(0.7f, 0.2f, direction.y);
        glm::vec3 color = glm::mix(kBackColor, kBellyColor, belly);
        float length =
            glm::mix(0.75f, 0.55f, belly) *
            glm::smoothstep(-0.98f, -0.8f, direction.y);  // short where it sits
        return builder.Add(BodyPoint(direction), direction,
                           glm::vec4(color, length), SkinnedModel::kFur, kBody,
                           false, glm::vec3(0.0f));
      });
  std::size_t last_body_triangle = builder.TriangleCount();
  builder.SmoothNormals(first_body_triangle, last_body_triangle);
  builder.GrowFur(first_body_triangle, last_body_triangle);

  // Head: short fur, darker on the muzzle, combed from the nose to the back of
  // the head
  std::size_t first_head_triangle =
      builder.Sphere(48, 36, [&](glm::vec3 direction) {
        float muzzle =
            glm::smoothstep(0.8f, 1.0f, glm::dot(direction, kMuzzle));
        glm::vec3 color = glm::mix(kHeadColor, kMuzzleColor, muzzle);
        return builder.Add(HeadPoint(direction), direction,
                           glm::vec4(color, glm::mix(0.45f, 0.18f, muzzle)),
                           SkinnedModel::kFur, kHead, false, glm::vec3(0.0f));
      });
  std::size_t last_head_triangle = builder.TriangleCount();
  builder.SmoothNormals(first_head_triangle, last_head_triangle);
  builder.GrowFur(first_head_triangle, last_head_triangle);
  // The fur follows the smoothed normals: down on the body, backwards on the
  // head
  for (std::size_t v = 0; v < model.positions.size(); ++v) {
    model.combs[v] = FurryModelBuilder::CombAlong(
        model.normals[v], model.parts[v] == kBody ? -kUp + 0.15f * kBackwards
                                                  : kBackwards - 0.3f * kUp);
  }

  // Wet black nose on top of the tip of the muzzle
  glm::vec3 nose_direction = glm::normalize(glm::vec3(0.0f, -0.12f, 1.0f));
  builder.Ellipsoid(HeadPoint(nose_direction) - nose_direction * 0.004f,
                    glm::vec3(0.038f, 0.026f, 0.026f), 14, 10,
                    glm::vec4(kNoseColor, 0.0f), SkinnedModel::kNose, kHead);

  // The mouth in the hollow under the muzzle: hidden by the lower jaw when it
  // is closed, dark when it opens
  glm::vec3 hollow = HeadPoint(kChin);
  builder.Ellipsoid(hollow + glm::vec3(0.0f, 0.004f, 0.012f),
                    glm::vec3(0.05f, 0.022f, 0.06f), 14, 10,
                    glm::vec4(kMouthColor, 0.0f), SkinnedModel::kMouth, kHead);

  // The famous orange front teeth: they come out under the upper lip at the
  // front of the muzzle and reach over the lower jaw
  glm::vec3 lip = HeadPoint(glm::normalize(glm::vec3(0.0f, -0.45f, 0.89f)));
  for (float side : {1.0f, -1.0f}) {
    builder.Ellipsoid(glm::vec3(0.0155f * side, lip.y - 0.012f, lip.z - 0.012f),
                      glm::vec3(0.0145f, 0.034f, 0.008f), 10, 8,
                      glm::vec4(kTeethColor, 0.0f), SkinnedModel::kTeeth,
                      kHead);
  }

  for (int side = 0; side < 2; ++side) {
    // Small dark eyes high on the sides of the head (in the space of the eye,
    // the origin is its center)
    builder.Eye(glm::vec3(0.0f), EyeGaze(side == 0), kEyeRadius,
                kEyeLeft + side);

    // Small round ears
    builder.FurryEllipsoid(glm::vec3(0.0f, 0.008f, 0.0f),
                           glm::vec3(0.022f, 0.038f, 0.034f), kHeadColor * 0.8f,
                           0.15f, -kUp, kEarLeft + side);
  }

  // Lower jaw: fills the hollow under the muzzle, furred like the head so that
  // it looks like one with it when the mouth is closed; the tongue and the
  // lower teeth on top of it (in the space of the jaw, the origin is its hinge)
  glm::vec3 chin_center =
      hollow + glm::vec3(0.0f, -0.004f, -0.004f) - kBeaverJaw;
  builder.FurryEllipsoid(chin_center, glm::vec3(0.075f, 0.042f, 0.08f),
                         glm::mix(kHeadColor, kMuzzleColor, 0.4f), 0.35f,
                         kBackwards - kUp, kJaw);
  builder.Ellipsoid(chin_center + glm::vec3(0.0f, 0.03f, 0.0f),
                    glm::vec3(0.04f, 0.014f, 0.05f), 12, 8,
                    glm::vec4(kTongueColor, 0.0f), SkinnedModel::kTongue, kJaw);
  for (float side : {1.0f, -1.0f}) {
    builder.Ellipsoid(chin_center + glm::vec3(0.009f * side, 0.034f, 0.058f),
                      glm::vec3(0.009f, 0.016f, 0.006f), 8, 6,
                      glm::vec4(kTeethColor, 0.0f), SkinnedModel::kTeeth, kJaw);
  }

  // Arms: from inside of the chest to the wrist, the hand with a bare palm,
  // five fingers and claws at its end (in the space of the wrist)
  using LoftPoint = FurryModelBuilder::LoftPoint;
  using LoftLook = FurryModelBuilder::LoftLook;
  for (int side = 0; side < 2; ++side) {
    const glm::vec3 mirror(side == 0 ? 1.0f : -1.0f, 1.0f, 1.0f);
    const glm::vec3 shoulder = kBeaverShoulder * mirror,
                    elbow = kBeaverElbow * mirror,
                    wrist = kBeaverWrist * mirror;
    builder.Loft(
        {{shoulder + glm::vec3(0.0f, 0.05f, 0.0f), 0.045f, 0.045f, 0.045f},
         {shoulder, 0.072f, 0.074f, 0.074f},
         {glm::mix(shoulder, elbow, 0.5f), 0.07f, 0.07f, 0.07f},
         {elbow, 0.057f, 0.054f, 0.056f},
         {glm::mix(elbow, wrist, 0.5f), 0.051f, 0.047f, 0.047f},
         {wrist, 0.036f, 0.032f, 0.032f},
         {glm::mix(elbow, wrist, 1.13f), 0.026f, 0.022f, 0.022f}},
        {{kArmLeft + side, 0.0f},
         {kForearmLeft + side, 3.0f, 0.8f},
         {kHandLeft + side, 5.0f, 0.5f}},
        18, 4, [](const LoftPoint& point) {
          float down = glm::smoothstep(3.0f, 5.5f, point.t);
          return LoftLook{
              glm::vec4(glm::mix(glm::mix(kBackColor, kBellyColor, 0.35f),
                                 kMuzzleColor, 0.6f * down),
                        glm::mix(0.55f, 0.2f, down)),
              point.along, 0.1f};
        });
    builder.Ellipsoid(
        glm::vec3(0.0f, -0.008f, 0.022f), glm::vec3(0.036f, 0.02f, 0.036f), 12,
        8, glm::vec4(kSkinColor, 0.0f), SkinnedModel::kFur, kHandLeft + side);
    builder.AddDigits({.base = glm::vec3(0.0f, -0.008f, 0.042f),
                       .count = 5,
                       .width = 0.05f,
                       .spread = 0.8f,
                       .length = 0.05f,
                       .thickness = 0.0092f,
                       .claw = 0.02f,
                       .color = kSkinColor,
                       .claw_color = kClawColor},
                      kHandLeft + side);
  }

  // Hind legs (in the space of the foot, the origin on the ground under the
  // heel): the shin rises into the haunch, the large foot lies flat on the
  // ground with five long toes webbed together and claws
  for (int part : {kFootLeft, kFootRight}) {
    builder.FurryEllipsoid(glm::vec3(0.0f, 0.085f, 0.0f),
                           glm::vec3(0.075f, 0.1f, 0.085f), kBackColor, 0.55f,
                           -kUp, part);
    builder.Ellipsoid(glm::vec3(0.0f, 0.022f, 0.08f),
                      glm::vec3(0.065f, 0.022f, 0.12f), 16, 8,
                      glm::vec4(kSkinColor, 0.0f), SkinnedModel::kFur, part);
    // The web between the toes: a flat fan
    builder.Ellipsoid(
        glm::vec3(0.0f, 0.012f, 0.19f), glm::vec3(0.1f, 0.01f, 0.085f), 16, 6,
        glm::vec4(kSkinColor * 0.8f, 0.0f), SkinnedModel::kFur, part);
    builder.AddDigits({.base = glm::vec3(0.0f, 0.025f, 0.15f),
                       .count = 5,
                       .width = 0.05f,
                       .spread = 0.75f,
                       .length = 0.125f,
                       .thickness = 0.0145f,
                       .claw = 0.02f,
                       .color = kSkinColor,
                       .claw_color = kClawColor},
                      part);
  }

  // Tail: a furry root that grows out of the back of the body (part of the
  // body) and the flat, oval paddle with scales lying on the ground behind it
  // (in the space of the tail, which turns at the end of the root)
  builder.FurryEllipsoid(glm::vec3(0.0f, 0.045f, -0.34f),
                         glm::vec3(0.085f, 0.048f, 0.17f), kBackColor, 0.45f,
                         kBackwards, kBody);
  const glm::vec3 paddle_center(0.0f, -0.008f, -0.18f),
      paddle_radii(0.15f, 0.022f, 0.26f);
  const std::size_t first_tail_vertex = model.positions.size();
  builder.Sphere(32, 24, [&](glm::vec3 d) {
    // Narrower where it joins the root
    float width = 0.5f + 0.5f * glm::smoothstep(0.95f, 0.2f, d.z);
    glm::vec3 position =
        paddle_center + d * paddle_radii * glm::vec3(width, 1.0f, 1.0f);
    // Rows of scales: darker grooves in a diamond pattern
    float u = (position.x + position.z) * 150.0f,
          v = (position.x - position.z) * 150.0f;
    float grooves = std::min(std::abs(std::sin(u)), std::abs(std::sin(v)));
    glm::vec3 color =
        kTailColor *
        glm::mix(0.55f, 1.15f, glm::smoothstep(0.0f, 0.35f, grooves));
    return builder.Add(position,
                       d / (paddle_radii * glm::vec3(width, 1.0f, 1.0f)),
                       glm::vec4(color, 0.0f), SkinnedModel::kFur, kTail);
  });
  // It bends in the middle
  const glm::vec3 tip = Joints()[kTailTip] - Joints()[kTail];
  for (std::size_t v = first_tail_vertex; v < model.positions.size(); ++v) {
    float bend =
        glm::smoothstep(tip.z + 0.14f, tip.z - 0.14f, model.positions[v].z);
    if (bend > 0.5f) {
      model.parts[v] = kTailTip;
      model.positions[v] -= tip;
      model.blend_parts[v] = kTail;
      model.blend_weights[v] = 1.0f - bend;
    } else {
      model.blend_parts[v] = kTailTip;
      model.blend_weights[v] = bend;
    }
  }
  BendBody(model);

  // A stick of willow: brown bark, the ends gnawed off
  builder.Ellipsoid(glm::vec3(0.0f), glm::vec3(0.19f, 0.017f, 0.017f), 12, 10,
                    glm::vec4(kBarkColor, 0.0f), SkinnedModel::kFur, kStick);
  for (float side : {1.0f, -1.0f}) {
    builder.Ellipsoid(glm::vec3(0.15f * side, 0.0f, 0.0f),
                      glm::vec3(0.052f, 0.0135f, 0.0135f), 10, 8,
                      glm::vec4(kWoodColor, 0.0f), SkinnedModel::kFur, kStick);
  }
  // ... and a twig
  builder.Ellipsoid(glm::vec3(-0.07f, 0.022f, 0.008f),
                    glm::vec3(0.007f, 0.03f, 0.007f), 8, 6,
                    glm::vec4(kBarkColor, 0.0f), SkinnedModel::kFur, kStick);
  return model;
}

}  // namespace bibo::scene
