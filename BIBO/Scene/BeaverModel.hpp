#ifndef BIBO_SCENE_BEAVERMODEL_HPP_
#define BIBO_SCENE_BEAVERMODEL_HPP_
#include <array>
#include <glm/glm.hpp>

#include "FurryModel.hpp"

namespace bibo {
namespace scene {
// Joints of the parts of the beaver (model space of the body, the jaw: of the
// head)
constexpr glm::vec3 kBeaverNeck(0.0f, 0.74f, 0.04f);
constexpr glm::vec3 kBeaverJaw(0.0f, 0.025f, 0.11f);
// where the paddle of the tail joins its furry root
constexpr glm::vec3 kBeaverTail(0.0f, 0.03f, -0.42f);
// left, the right one mirrored (the shoulder is inside the chest)
constexpr glm::vec3 kBeaverShoulder(0.15f, 0.58f, 0.09f);
constexpr glm::vec3 kBeaverElbow(0.215f, 0.455f, 0.07f);
constexpr glm::vec3 kBeaverWrist(0.16f, 0.385f, 0.2f);
// where the upper body bends
constexpr glm::vec3 kBeaverChest(0.0f, 0.38f, -0.03f);
// left heel on the ground, under the haunch
constexpr glm::vec3 kBeaverFoot(0.16f, 0.0f, 0.1f);
// Height of the top of the head when it sits upright
constexpr float kBeaverHeight = 1.05f;

/**
 * The beaver for the renderer of the bear (FurryModel), sitting upright on its
 * hind legs: a pear shaped body with thick brown fur and round haunches, a
 * round head with a blunt muzzle, big orange front teeth, a black nose, small
 * dark eyes and round ears, a lower jaw under the muzzle that opens when it
 * talks, arms with elbows and clawed hands in front of the belly, large webbed
 * hind feet under the haunches and the flat, scaly tail lying on the ground
 * behind it. Every part is in its own space with the origin at its joint (see
 * the constants above and Joints()). The skin bends at the waist, the elbows
 * and in the tail; the other parts reach into the body (or the head), so they
 * stay connected when they move. The eyes are parts of their own, so that they
 * can look somewhere, and there is the stick it gnaws at. Model space: +Z
 * forward, +Y up, +X left, the origin on the ground under the body, about 1
 * high (scaled up in the world, Beaver::kScale). Generated, the same every
 * time.
 */
struct BeaverModel : FurryModel {
  enum Part {
    kBody = 0,
    kHead,
    kJaw,
    kTail,
    kArmLeft,
    kArmRight,
    kFootLeft,
    kFootRight,
    kEyeLeft,
    kEyeRight,
    kChest,
    kForearmLeft,
    kForearmRight,
    kHandLeft,
    kHandRight,
    kEarLeft,
    kEarRight,
    kTailTip,
    kStick,  // its middle, it lies along x
    kPartCount
  };

  // A sphere around it in every pose, in the space of kBody
  static constexpr glm::vec3 kBoundsCenter{0.0f, 0.5f, 0.0f};
  static constexpr float kBoundsRadius = 1.05f;

  static BeaverModel Build();
  /**
   * Origins of the parts (FurryModel::joints)
   */
  static const std::array<glm::vec3, kPartCount>& Joints();
  /**
   * Center of an eye in the space of the head (the eyes turn around it, their
   * parts have the origin there)
   */
  static glm::vec3 EyeCenter(bool left);
  /**
   * Where an eye looks when it is not turned (in the space of the head)
   */
  static glm::vec3 EyeGaze(bool left);
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_BEAVERMODEL_HPP_
