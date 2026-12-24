#include "Limb.hpp"

#include "../Animation/InverseKinematics.hpp"
#include "../Util/Math.hpp"

namespace bibo::scene {

namespace {
// A limb is never quite straight (radians, else it does not know where to bend)
const float kMinimumBend = 0.02f;

/**
 * Axes with y along a bone, x as close as possible to a direction across it
 */
glm::mat3 BoneAxes(glm::vec3 along, glm::vec3 across) {
  glm::vec3 y = glm::normalize(along);
  glm::vec3 x = across - y * glm::dot(across, y);
  x = glm::length(x) > 1e-5f
          ? glm::normalize(x)
          : glm::normalize(glm::cross(y, math::kForward + 0.1f * math::kUp));
  return glm::mat3(x, y, glm::cross(x, y));
}
}  // namespace

LimbPose SolveLimb(const LimbBones& bones, float scale, glm::vec3 root,
                   glm::vec3 target, glm::vec3 pole) {
  animation::TwoBoneSolution solution = animation::SolveTwoBoneIk(
      root, glm::distance(bones.root, bones.middle) * scale,
      glm::distance(bones.middle, bones.end) * scale, target, root + pole,
      kMinimumBend);
  const glm::vec3 rest_across = glm::cross(bones.pole, bones.end - bones.root);
  const glm::vec3 across = glm::cross(pole, solution.end - root);
  auto turn = [&](glm::vec3 rest, glm::vec3 now) {
    return BoneAxes(now, across) * glm::transpose(BoneAxes(rest, rest_across));
  };
  LimbPose pose;
  pose.middle = solution.joint;
  pose.end = solution.end;
  pose.upper = turn(bones.middle - bones.root, solution.joint - root);
  pose.lower = turn(bones.end - bones.middle, solution.end - solution.joint);
  return pose;
}

}  // namespace bibo::scene
