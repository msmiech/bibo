#ifndef BIBO_SCENE_SQUIRRELMODEL_HPP_
#define BIBO_SCENE_SQUIRRELMODEL_HPP_
#include <glm/glm.hpp>

#include "FurryModel.hpp"

namespace bibo {
namespace scene {
// Joints of the parts of the squirrel (model space of the body) when it stands
// on all fours
// it sits up around this point (on the middle line)
constexpr glm::vec3 kSquirrelHips(0.0f, 0.13f, -0.1f);
constexpr glm::vec3 kSquirrelNeck(0.0f, 0.2f, 0.14f);
// where the tail grows out of the body
constexpr glm::vec3 kSquirrelTail(0.0f, 0.16f, -0.16f);
// left, the right one mirrored (inside the chest)
constexpr glm::vec3 kSquirrelShoulder(0.045f, 0.13f, 0.1f);
// left hip joint, the right one mirrored
constexpr glm::vec3 kSquirrelHip(0.055f, 0.14f, -0.1f);
// Length of the legs from their joint to the ground
constexpr float kSquirrelFrontLeg = 0.13f, kSquirrelHindLeg = 0.14f;
// Height of the back when it stands on all fours, of the tip of its tail above
// the root
constexpr float kSquirrelHeight = 0.25f, kSquirrelTailHeight = 0.36f;

/**
 * The red squirrel for the renderer of the bear (FurryModel), standing on all
 * fours: a slim, red-brown body with round haunches and a white belly, a round
 * head with a short muzzle, large dark eyes, a small nose and ears with long
 * tufts, short front legs with little hands, strong hind legs with long feet
 * and the bushy tail, which stands up behind it in an S. Every part is in its
 * own space with the origin at its joint (see the constants above), the parts
 * reach into the body, so they stay connected when they move. Model space: +Z
 * forward, +Y up, +X left, the origin on the ground under the body, the body is
 * about 0.4 long (scaled up in the world, Squirrel::kScale). Generated, the
 * same every time.
 */
struct SquirrelModel : FurryModel {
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

  static SquirrelModel Build();
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_SQUIRRELMODEL_HPP_
