#ifndef BIBO_SCENE_CREATUREMESHES_HPP_
#define BIBO_SCENE_CREATUREMESHES_HPP_
#include <glm/glm.hpp>

#include "../World/VegetationMeshes.hpp"

namespace bibo {
namespace scene {
/**
 * The salmon, the seagulls, the splashes of water and the crumbs of earth as
 * parts that move separately, and the glowing exclamation mark above the beaver
 * that offers a quest (drawn by the CreatureRenderer, the hedgehogs and the
 * beaver are drawn like the bear, see FurryModel). In model space +Z is forward
 * and +Y up, the origin is in the middle of the fish, which is 1 long, and in
 * the middle of the body of the seagull, which is about 0.55 long.
 */
enum class CreatureModel {
  kSalmonHead,  // from the gills to the snout (eaten first)
  kSalmonBody,
  // Skin where the head and the tail join the body (origin at the joint), only
  // there while both sides are
  kSalmonNeck,
  kSalmonWaist,
  // origin at the joint to the body (z = kSalmonTailJoint of the whole fish),
  // it wiggles
  kSalmonTail,
  kDroplet,  // splash of water, radius 1
  // glowing golden exclamation mark, 1 high, the origin at its bottom
  kQuestMarker,
  // the same in blue: a quest that was completed and can be done again
  kQuestMarkerRepeatable,
  kClod,  // crumb of earth that a badger throws up, radius 1
  // The seagull: the white body with the neck and the tail
  kSeagullBody,
  // The head with the upper half of the yellow beak (origin at the neck)
  kSeagullHead,
  kSeagullBeak,  // the lower half (origin at its hinge)
  // both wings folded on its back, for a gull on the ground (origin of the
  // body)
  kSeagullFoldedWings,
  kSeagullLeg,  // from the hip (the origin) to the ground
  // The spread wings of a gull in the air, each in two parts that flap
  // separately: from the shoulder (the origin) to the wrist, and from the wrist
  // (the origin) to the tip
  kSeagullWingInnerLeft,
  kSeagullWingInnerRight,
  kSeagullWingOuterLeft,
  kSeagullWingOuterRight,
  // What there is to find (TreasureMeshes): a piece of honeycomb and a fallen
  // star, both with a radius of 1, facing +Z
  kHoneycomb,
  kStar,
  // A bottle with a letter in it, from its bottom at y = -1 to its cork at 1
  kBottle,
  // The chest of the captain: the origin on the ground, the lock at +Z, and its
  // lid (origin at its hinge, kChestHinge of the chest)
  kChest,
  kChestLid,
  // An ice floe with a radius of about 1, the origin at the water line. The
  // bear walks on the same mesh.
  kIceFloe,
  // The dolphin and the whale, 2 long from the snout to the flukes. The tail
  // has its origin at its joint (kDolphinTailJoint, kWhaleTailJoint).
  kDolphin,
  kDolphinTail,
  kWhale,
  kWhaleTail,
  // The left wings of two kinds of butterflies (origin at the body, they reach
  // to x = 1), turned around +Z they are the right ones
  kButterflyWingOrange,
  kButterflyWingBlue,
  kCount
};
constexpr int kCreatureModelCount = static_cast<int>(CreatureModel::kCount);

// Where the parts of the salmon meet (along its length, -0.5 tail to 0.5 snout)
constexpr float kSalmonHeadJoint = 0.2f;
constexpr float kSalmonTailJoint = -0.15f;

// The seagull: where the left wing grows out of the body (the right one
// mirrored), the wrist in the space of the inner wing, and how high the middle
// of the body is above the ground when it stands
constexpr glm::vec3 kSeagullShoulder(0.055f, 0.035f, 0.05f);
constexpr glm::vec3 kSeagullWrist(0.27f, 0.0f, 0.01f);
constexpr float kSeagullStandHeight = 0.19f;
// ... the neck, the hinge of the beak in the space of the head, and the left
// hip (the right one mirrored)
constexpr glm::vec3 kSeagullNeck(0.0f, 0.05f, 0.135f);
constexpr glm::vec3 kSeagullHinge(0.0f, 0.032f, 0.088f);
constexpr glm::vec3 kSeagullHip(0.03f, -0.045f, -0.01f);

constexpr glm::vec3 kChestHinge(0.0f, 0.42f, -0.36f);
constexpr float kDolphinTailJoint = -0.4f;
constexpr float kWhaleTailJoint = -0.4f;

/**
 * Generated, the same every time
 */
world::VegetationMesh BuildCreatureModel(CreatureModel model);
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_CREATUREMESHES_HPP_
