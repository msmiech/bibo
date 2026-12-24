#include "QuadrupedModel.hpp"

#include <vector>

#include "../Util/Math.hpp"

namespace bibo::scene {

using math::kForward;
using math::kUp;

void AddLeg(FurryModelBuilder& builder, const QuadrupedSkeleton& skeleton,
            int leg, const LegShape& shape, const PawShape& paw) {
  using Parts = QuadrupedParts;
  using Ring = FurryModelBuilder::Ring;
  const std::vector<glm::vec3> joints = skeleton.Joints();
  const int upper = Parts::Upper(leg), lower = Parts::Lower(leg),
            paw_part = Parts::Paw(leg);
  const glm::vec3 root = joints[upper], knee = joints[lower],
                  ankle = joints[paw_part];
  auto ring = [](glm::vec3 center, float radius, float flat) {
    return Ring{center, flat * radius, radius, radius};
  };
  // Flat where it lies against the body, round below
  std::vector<Ring> rings = {
      ring(root + 0.12f * (root - knee), shape.root, 0.75f),
      ring(glm::mix(root, knee, 0.45f), shape.thigh, 0.75f),
      ring(knee, shape.knee, 0.9f),
      ring(glm::mix(knee, ankle, 0.5f), shape.shin, 0.95f),
      ring(ankle, shape.ankle, 1.0f)};
  const int parent = leg < 2 ? Parts::kChest : Parts::kBody;
  builder.Loft(
      rings,
      {{parent, 0.0f},
       {upper, 0.35f, 0.35f},
       {lower, 2.0f, 0.5f},
       {paw_part, 3.9f, 0.3f}},
      12, 3, [&](const FurryModelBuilder::LoftPoint& point) {
        float down = glm::smoothstep(1.0f, 2.8f, point.t);
        return FurryModelBuilder::LoftLook{
            glm::vec4(glm::mix(shape.upper_color, shape.lower_color, down),
                      glm::mix(shape.upper_fur, shape.lower_fur, down)),
            point.along - 0.3f * kForward};
      });

  // The paw lies flat on the ground
  const float sole = 0.45f * paw.height;
  glm::vec3 heel(ankle.x, sole, ankle.z);
  builder.Loft(
      {{heel - kForward * paw.heel, 0.7f * paw.width, 0.9f * paw.height, sole},
       {heel + kForward * (0.45f * paw.length), 0.8f * paw.width,
        0.75f * paw.height, sole},
       {heel + kForward * paw.length, paw.width, 0.5f * paw.height, sole}},
      {{paw_part, 0.0f}}, 12, 3,
      [&](const FurryModelBuilder::LoftPoint& point) {
        float bare = glm::smoothstep(1.2f, 2.0f, point.t);
        return FurryModelBuilder::LoftLook{
            glm::vec4(paw.color, paw.fur * (1.0f - bare)),
            kForward - 0.3f * kUp};
      });
  FurryModelBuilder::Digits toes = paw.toes;
  toes.base = heel + kForward * (paw.length + 0.2f * paw.width) - ankle;
  toes.width = 1.5f * paw.width;
  builder.AddDigits(toes, paw_part);
}

}  // namespace bibo::scene
