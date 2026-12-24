#ifndef BIBO_SCENE_SQUIRRELMODEL_HPP_
#define BIBO_SCENE_SQUIRRELMODEL_HPP_
#include <glm/glm.hpp>

#include "FurryModel.hpp"
#include "Quadruped.hpp"

namespace bibo {
namespace scene {
// Height of the back when it stands on all fours, of the tip of its tail above
// the root
constexpr float kSquirrelHeight = 0.25f, kSquirrelTailHeight = 0.36f;

/**
 * The red squirrel for the renderer of the bear (FurryModel), standing on all
 * fours: a slim, red-brown body with round haunches and a white belly, a round
 * head with a short muzzle, large dark eyes, a small nose, white
 * cheeks and ears with long tufts, short front legs with little hands,
 * strong, folded hind legs with long feet and the bushy tail, which stands up
 * behind it in an S. The skin bends at the joints (see QuadrupedParts and
 * Skeleton()). In the space of its body there is also the hazelnut it holds
 * while it nibbles. Model space: +Z forward, +Y up, +X left, the origin on the
 * ground under the body, the body is about 0.4 long (scaled up in the world,
 * Squirrel::kScale). Generated, the same every time.
 */
struct SquirrelModel : FurryModel, QuadrupedParts {
  static constexpr int kNut = QuadrupedParts::kPartCount;
  static constexpr int kPartCount = kNut + 1;

  // A sphere around it in every pose, in the space of kBody
  static constexpr glm::vec3 kBoundsCenter{0.0f, 0.05f, 0.05f};
  static constexpr float kBoundsRadius = 0.55f;

  static SquirrelModel Build();
  static const QuadrupedSkeleton& Skeleton();
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_SQUIRRELMODEL_HPP_
