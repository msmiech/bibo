#ifndef BIBO_SCENE_IDLEMOTION_HPP_
#define BIBO_SCENE_IDLEMOTION_HPP_
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "../Util/Math.hpp"
#include "../World/Noise.hpp"

namespace bibo {
namespace scene {
/**
 * Small movements that make an animal look alive: they go on by themselves
 * whatever the animal does. They only depend on the time and a seed, so they
 * are the same every time and do not care how long the steps of the updates
 * are.
 */
namespace idle {
/**
 * Something quick that happens once in every period, at another moment each
 * time (a blink, the twitch of an ear)
 * @param seed Animals (and ears) with other seeds do it at other times
 * @return 0 most of the time, up to 1 and back while it happens
 */
inline float Pulse(float time, float period, float duration,
                   std::uint32_t seed) {
  float turn = std::floor(time / period);
  std::uint32_t hash =
      world::noise::Hash(static_cast<int>(turn), 0, seed ^ 0x5bd1e995u);
  float start = (period - duration) * static_cast<float>(hash >> 8) *
                (1.0f / 16777216.0f);
  float t = (time - turn * period - start) / duration;
  return t > 0.0f && t < 1.0f ? std::sin(math::kPi * t) : 0.0f;
}

/**
 * How far the eyes are closed (0 to 1): they blink every few seconds
 */
inline float Blink(float time, std::uint32_t seed) {
  return std::min(1.0f, 1.6f * Pulse(time, 3.4f, 0.2f, seed));
}

/**
 * Smooth wandering between -1 and 1, e.g. for a head that looks around
 */
inline float Wander(float time, std::uint32_t seed) {
  float phase = static_cast<float>(seed % 628u) * 0.01f;
  return std::sin(time + phase) * std::sin(0.43f * time + 2.0f * phase + 1.0f);
}
}  // namespace idle

/**
 * A value that follows its target like a weight on a spring: it lags behind and
 * swings a bit further (a tail when its animal turns or stops)
 */
class Spring {
 public:
  /**
   * @param frequency How fast it swings (radians per second)
   * @param damping 1: it does not swing over, less: it does
   */
  explicit Spring(float frequency, float damping = 0.45f)
      : frequency_(frequency), damping_(damping) {}

  void Reset(float value = 0.0f) {
    value_ = value;
    velocity_ = 0.0f;
  }
  void Update(float target, float time_delta) {
    // In small steps: stable for long updates as well
    int steps = std::clamp(
        static_cast<int>(std::ceil(time_delta * frequency_ * 4.0f)), 1, 32);
    float step =
        std::min(time_delta / static_cast<float>(steps), 0.5f / frequency_);
    for (int i = 0; i < steps; ++i) {
      velocity_ += (frequency_ * frequency_ * (target - value_) -
                    2.0f * damping_ * frequency_ * velocity_) *
                   step;
      value_ += velocity_ * step;
    }
  }
  float Get() const { return value_; }

 private:
  float frequency_, damping_;
  float value_ = 0.0f, velocity_ = 0.0f;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_IDLEMOTION_HPP_
