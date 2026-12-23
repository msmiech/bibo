#include "Math.hpp"

namespace bibo::math {

glm::quat RotationBetween(glm::vec3 from, glm::vec3 to) {
  float from_length = glm::length(from), to_length = glm::length(to);
  if (from_length < 1e-8f || to_length < 1e-8f) {
    return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
  }
  from /= from_length;
  to /= to_length;
  float cosine = glm::dot(from, to);
  if (cosine < -0.99999f) {
    // Opposite directions: half a turn around any perpendicular axis
    glm::vec3 axis = glm::cross(glm::vec3(1.0f, 0.0f, 0.0f), from);
    if (glm::dot(axis, axis) < 1e-6f) {
      axis = glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), from);
    }
    return glm::angleAxis(kPi, glm::normalize(axis));
  }
  glm::vec3 axis = glm::cross(from, to);
  return glm::normalize(glm::quat(1.0f + cosine, axis.x, axis.y, axis.z));
}

}  // namespace bibo::math
