#ifndef BIBO_SCENE_RACCOONMODEL_HPP_
#define BIBO_SCENE_RACCOONMODEL_HPP_
#include <glm/glm.hpp>

#include "FurryModel.hpp"
#include "Quadruped.hpp"

namespace bibo {
namespace scene {
// Height of the back when it stands on all fours
constexpr float kRaccoonHeight = 0.5f;

/**
 * The raccoon for the renderer of the bear (FurryModel), standing on all fours:
 * a round, gray body with thick fur that is higher at the hips, a broad head
 * with a pointed muzzle, the black mask around its eyes framed with white, a
 * black nose, pointed ears with white rims, a lower jaw that opens when it
 * chatters, slim legs with black, hand-like paws and the bushy tail with dark
 * rings. It can rear up on its hind legs (Raccoon). The skin bends at the
 * joints (see QuadrupedParts and Skeleton()). Model space: +Z forward, +Y up,
 * +X left, the origin on the ground under the body, about 1 long (scaled up in
 * the world, Raccoon::kScale). Generated, the same every time.
 */
struct RaccoonModel : FurryModel, QuadrupedParts {
  // A sphere around it in every pose, in the space of kBody
  static constexpr glm::vec3 kBoundsCenter{0.0f, 0.1f, 0.1f};
  static constexpr float kBoundsRadius = 0.8f;

  /**
   * @param girth How round its belly is (1: an ordinary raccoon, more: a well
   * fed one)
   */
  static RaccoonModel Build(float girth = 1.0f);
  static const QuadrupedSkeleton& Skeleton();
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_RACCOONMODEL_HPP_
