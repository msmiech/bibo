#ifndef BIBO_SCENE_HEDGEHOGMODEL_HPP_
#define BIBO_SCENE_HEDGEHOGMODEL_HPP_
#include <array>
#include <glm/glm.hpp>

#include "FurryModel.hpp"

namespace bibo {
namespace scene {
// Where the feet of the hedgehog are under its body (model space, front left;
// the others mirrored)
constexpr float kHedgehogFootSide = 0.16f;
constexpr float kHedgehogFootFront = 0.13f;
constexpr float kHedgehogFootBack = -0.22f;
// Center and radius of the round body (without the spines), for the collisions
constexpr float kHedgehogBodyHeight = 0.25f;
constexpr float kHedgehogBodyRadius = 0.33f;

// Where the head joins the body
constexpr glm::vec3 kHedgehogNeck(0.0f, 0.2f, 0.17f);

/**
 * The hedgehog for the renderer of the bear (FurryModel): a round back full of
 * spines with short fur underneath, a head with a pointed snout, dark eyes in a
 * dark mask, a wet nose and round ears that look out from under the spines, and
 * four short legs with claws. The legs are in the space of their foot (origin
 * on the ground under it), the eyes and the ears in the space of their joint,
 * the head in the space of the neck. Model space: +Z forward, +Y up, the origin
 * on the ground under the body, about 1 long (scaled up in the world,
 * Hedgehog::kScale). Generated, the same every time.
 */
struct HedgehogModel : FurryModel {
  enum Part {
    kBody = 0,
    kFootFrontLeft = 1,
    kFootFrontRight,
    kFootHindLeft,
    kFootHindRight,
    kHead,
    kEyeLeft,
    kEyeRight,
    kEarLeft,
    kEarRight,
    kPartCount
  };

  static HedgehogModel Build();
  /**
   * Origins of the parts (FurryModel::joints)
   */
  static const std::array<glm::vec3, kPartCount>& Joints();
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_HEDGEHOGMODEL_HPP_
