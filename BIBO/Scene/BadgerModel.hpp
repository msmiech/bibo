#ifndef BIBO_SCENE_BADGERMODEL_HPP_
#define BIBO_SCENE_BADGERMODEL_HPP_
#include <glm/glm.hpp>

#include "FurryModel.hpp"
#include "Quadruped.hpp"

namespace bibo {
namespace scene {
// Height of the back
constexpr float kBadgerHeight = 0.32f;

/**
 * The European badger for the renderer of the bear (FurryModel): a low, broad,
 * wedge shaped body with coarse silver-gray fur, a black belly and short,
 * strong black legs with long claws for digging, a long white head with two
 * black stripes from the nose over the eyes to the small ears with white tips,
 * a black nose and a short, pale tail. The skin bends at the joints (see
 * QuadrupedParts and Skeleton()). Model space: +Z forward, +Y up,
 * +X left, the origin on the ground under the body, about 0.8 long (scaled up
 * in the world, Badger::kScale). Generated, the same every time.
 */
struct BadgerModel : FurryModel, QuadrupedParts {
  // A sphere around it in every pose, in the space of kBody
  static constexpr glm::vec3 kBoundsCenter{0.0f, 0.0f, 0.15f};
  static constexpr float kBoundsRadius = 0.6f;

  static BadgerModel Build();
  static const QuadrupedSkeleton& Skeleton();
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_BADGERMODEL_HPP_
