#ifndef BIBO_SCENE_LIMB_HPP_
#define BIBO_SCENE_LIMB_HPP_
#include <glm/glm.hpp>

namespace bibo {
namespace scene {
/**
 * The two bones of an arm or a leg in the space of the model at rest
 */
struct LimbBones {
  glm::vec3 root, middle, end;  // e.g. shoulder, elbow, wrist
  glm::vec3 pole;               // direction in which the middle joint points
};

/**
 * How a limb is bent: where its joints are and how its bones are turned from
 * how they lie in the model at rest
 */
struct LimbPose {
  glm::vec3 middle, end;
  glm::mat3 upper, lower;
};

/**
 * Bends a limb so that its end is at a target (or as close to it as it can
 * reach)
 * @param root Where the limb starts now, scale: size of the model
 * @param pole Direction in which the middle joint points now
 */
LimbPose SolveLimb(const LimbBones& bones, float scale, glm::vec3 root,
                   glm::vec3 target, glm::vec3 pole);
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_LIMB_HPP_
