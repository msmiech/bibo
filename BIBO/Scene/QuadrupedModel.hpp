#ifndef BIBO_SCENE_QUADRUPEDMODEL_HPP_
#define BIBO_SCENE_QUADRUPEDMODEL_HPP_
#include <glm/glm.hpp>

#include "FurryModel.hpp"
#include "Quadruped.hpp"

namespace bibo {
namespace scene {
/**
 * What the models of the animals on four legs have in common: legs that bend at
 * the knees and the ankles and end in a paw with toes and claws
 */
struct LegShape {
  // Radius at the hip or the shoulder, in the middle of the upper half, at the
  // knee, in the middle of the lower half, at the ankle
  float root = 0.05f, thigh = 0.05f, knee = 0.03f, shin = 0.025f, ankle = 0.02f;
  glm::vec3 upper_color = glm::vec3(0.1f), lower_color = glm::vec3(0.05f);
  float upper_fur = 0.5f, lower_fur = 0.3f;  // length (0 to 1)
};

struct PawShape {
  // From the ankle to the toes, half its width there, height of the instep
  float length = 0.05f, width = 0.03f, height = 0.02f;
  float heel = 0.01f;  // how far it reaches behind the ankle
  glm::vec3 color = glm::vec3(0.05f);
  float fur = 0.0f;
  FurryModelBuilder::Digits toes;  // (the base follows from the paw)
};

/**
 * A leg from inside the body to the ground
 * @param leg 0 to 3: front left, front right, hind left, hind right
 */
void AddLeg(FurryModelBuilder& builder, const QuadrupedSkeleton& skeleton,
            int leg, const LegShape& shape, const PawShape& paw);
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_QUADRUPEDMODEL_HPP_
