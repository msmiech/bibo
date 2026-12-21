#ifndef BIBO_UTIL_MATH_HPP_
#define BIBO_UTIL_MATH_HPP_

#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <numbers>
#include <random>

namespace bibo {
/**
 * Small functions and constants that several parts of the game need. What GLM
 * already has (e.g. glm::smoothstep, glm::mix) is not repeated here.
 */
namespace math {
inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kTau = 2.0f * kPi;

// The axes of the models and of the world: an animal looks along kForward
inline constexpr glm::vec3 kUp(0.0f, 1.0f, 0.0f);
inline constexpr glm::vec3 kLeft(1.0f, 0.0f, 0.0f);
inline constexpr glm::vec3 kForward(0.0f, 0.0f, 1.0f);

/**
 * @return The position on the ground (without the height)
 */
inline glm::vec2 Flat(glm::vec3 position) {
  return glm::vec2(position.x, position.z);
}

/**
 * @return The same angle between -pi and pi
 */
inline float WrapAngle(float angle) { return std::remainder(angle, kTau); }

/**
 * Eases in and out: 0 up to t = 0, 1 from t = 1 on
 */
inline float Smooth(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

/**
 * 0 at the start and the end of an animation, 1 in between (blends in and out
 * over fade seconds)
 */
inline float Envelope(float time, float duration, float fade) {
  if (time < 0.0f || time > duration) {
    return 0.0f;
  }
  return Smooth(time / fade) * Smooth((duration - time) / fade);
}

/**
 * Minimum with a smooth transition of the width k where a and b are close
 */
inline float SmoothMin(float a, float b, float k) {
  float h = std::clamp(0.5f + 0.5f * (b - a) / k, 0.0f, 1.0f);
  return glm::mix(b, a, h) - k * h * (1.0f - h);
}

/**
 * Interpolation factor for smoothing a value towards a target independent of
 * the frame rate (value += (target - value) * SmoothingFactor(...))
 * @param half_life Time after which half of the distance to the target is
 * covered
 */
inline float SmoothingFactor(float half_life, float time_delta) {
  return half_life > 0.0f ? 1.0f - std::exp2(-time_delta / half_life) : 1.0f;
}

/**
 * @return The value after it moved towards the target for time_delta
 * @param half_life See SmoothingFactor
 */
inline float Approach(float value, float target, float half_life,
                      float time_delta) {
  return value + (target - value) * SmoothingFactor(half_life, time_delta);
}

inline glm::mat4 Translation(glm::vec3 offset) {
  return glm::translate(glm::mat4(1.0f), offset);
}

inline glm::mat4 RotationX(float angle) {
  return glm::rotate(glm::mat4(1.0f), angle, kLeft);
}

inline glm::mat4 RotationY(float angle) {
  return glm::rotate(glm::mat4(1.0f), angle, kUp);
}

/**
 * Shortest rotation that turns one direction into another (the directions do
 * not need to be normalized)
 */
glm::quat RotationBetween(glm::vec3 from, glm::vec3 to);

/**
 * @return Random number from 0 up to (not including) 1. The distributions of
 * the standard library return other numbers with every compiler, these are the
 * same everywhere.
 */
inline float Random01(std::mt19937& random) {
  return static_cast<float>(random() >> 8) * (1.0f / 16777216.0f);
}

/**
 * @return Random number between from and to, see Random01
 */
inline float Uniform(std::mt19937& random, float from, float to) {
  return from + (to - from) * Random01(random);
}
}  // namespace math
}  // namespace bibo

#endif  // BIBO_UTIL_MATH_HPP_
