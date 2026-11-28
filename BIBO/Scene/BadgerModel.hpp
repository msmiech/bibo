#ifndef BIBO_SCENE_BADGERMODEL_HPP_
#define BIBO_SCENE_BADGERMODEL_HPP_
#include <glm/glm.hpp>

#include "FurryModel.hpp"

namespace bibo {
namespace scene {
// Joints of the parts of the badger (model space of the body)
constexpr glm::vec3 kBadgerNeck(0.0f, 0.2f, 0.25f);
// where the tail grows out of the body
constexpr glm::vec3 kBadgerTail(0.0f, 0.2f, -0.29f);
// left, the right one mirrored (inside the chest)
constexpr glm::vec3 kBadgerShoulder(0.085f, 0.17f, 0.17f);
// left hip joint, the right one mirrored
constexpr glm::vec3 kBadgerHip(0.09f, 0.17f, -0.17f);
// Length of the legs from their joint to the ground
constexpr float kBadgerLeg = 0.17f;
// Height of the back
constexpr float kBadgerHeight = 0.32f;

/**
 * The European badger for the renderer of the bear (FurryModel): a low, broad,
 * wedge shaped body with coarse silver-gray fur, a black belly and short,
 * strong black legs with long claws for digging, a long white head with two
 * black stripes from the nose over the eyes to the small ears with white tips,
 * a black nose and a short, pale tail. Every part is in its own space with the
 * origin at its joint (see the constants above), the parts reach into the
 * body, so they stay connected when they move. Model space: +Z forward, +Y up,
 * +X left, the origin on the ground under the body, about 0.8 long (scaled up
 * in the world, Badger::kScale). Generated, the same every time.
 */
struct BadgerModel : FurryModel {
  enum Part {
    kBody = 0,
    kHead,
    kTail,
    kFrontLeft,
    kFrontRight,
    kHindLeft,
    kHindRight,
    kPartCount
  };

  static BadgerModel Build();
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_BADGERMODEL_HPP_
