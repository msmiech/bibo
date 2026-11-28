#include "WaterWaves.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

#include "WorldGenerator.hpp"

namespace bibo::world {

namespace {
// A bit less than on earth: the waves roll in more calmly
const float kGravity = 7.5f;
// The swell is full where the sea is this deep
const float kDeepWater = 7.0f;
// No swell in water this far from the coast inland (the pools on the track)
const float kInlandCalm = 14.0f;
// How much of the swell is left behind the island
const float kLeeSwell = 0.45f;

// The waves: direction relative to the wind (degrees), length, amplitude and
// phase. Each one is about 1.6 times as long as the next, so their pattern
// does not repeat.
const struct Shape {
  float angle, length, amplitude, phase;
} kShapes[OceanWaves::kCount] = {
    {-12.0f, 41.0f, 0.5f, 0.0f},  {25.0f, 27.0f, 0.33f, 1.3f},
    {-38.0f, 17.0f, 0.19f, 4.1f}, {8.0f, 11.0f, 0.105f, 2.2f},
    {47.0f, 7.0f, 0.058f, 5.5f},  {-27.0f, 4.3f, 0.03f, 0.7f}};

float Smoothstep(float edge0, float edge1, float x) {
  float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}
}  // namespace

WaterMap::WaterMap(glm::vec2 origin, float size, int resolution,
                   float sea_level, std::vector<float> ground,
                   std::vector<float> swell)
    : origin_(origin),
      size_(size),
      resolution_(resolution),
      sea_level_(sea_level),
      ground_(std::move(ground)),
      swell_(std::move(swell)) {}

float WaterMap::Sample(const std::vector<float>& values,
                       glm::vec2 position) const {
  // Like a texture with linear filtering that is clamped to its edge: the
  // values are at the centers of the texels
  float last = static_cast<float>(resolution_ - 1);
  glm::vec2 texel = glm::clamp(
      (position - origin_) / size_ * static_cast<float>(resolution_) - 0.5f,
      glm::vec2(0.0f), glm::vec2(last));
  int column = std::min(static_cast<int>(texel.x), resolution_ - 2);
  int row = std::min(static_cast<int>(texel.y), resolution_ - 2);
  float fx = texel.x - static_cast<float>(column);
  float fz = texel.y - static_cast<float>(row);
  const float* at =
      &values[static_cast<std::size_t>(row) * resolution_ + column];
  return glm::mix(glm::mix(at[0], at[1], fx),
                  glm::mix(at[resolution_], at[resolution_ + 1], fx), fz);
}

float WaterMap::Swell(glm::vec2 position) const {
  return resolution_ < 2 ? 1.0f : Sample(swell_, position);
}

float WaterMap::Depth(glm::vec2 position) const {
  return resolution_ < 2 ? 100.0f : sea_level_ - Sample(ground_, position);
}

float WaterMap::SwellAt(const WorldGenerator& generator, glm::vec2 position,
                        float ground_height, glm::vec2 wind_direction) {
  float inland, cliff;
  generator.Coast(position, inland, cliff);
  float sea = 1.0f - Smoothstep(0.3f * kInlandCalm, kInlandCalm, inland);
  if (sea <= 0.0f) {
    return 0.0f;
  }
  float deep =
      Smoothstep(0.3f, kDeepWater, generator.GetSeaLevel() - ground_height);
  // Behind the island (seen from where the wind comes from) the sea is calmer,
  // up to a few hundred meters out
  glm::vec2 offset = position - generator.GetCenter();
  float distance = glm::length(offset);
  float downwind =
      distance > 1e-3f ? glm::dot(offset, wind_direction) / distance : 0.0f;
  float lee = Smoothstep(-0.1f, 0.8f, downwind) *
              (1.0f - Smoothstep(150.0f, 500.0f, -inland));
  return sea * glm::mix(kLap, 1.0f, deep * glm::mix(1.0f, kLeeSwell, lee));
}

OceanWaves::OceanWaves(glm::vec2 wind_direction) {
  float wind = std::atan2(wind_direction.y, wind_direction.x);
  for (int i = 0; i < kCount; ++i) {
    Wave& wave = waves_[i];
    float angle = wind + glm::radians(kShapes[i].angle);
    wave.direction = glm::vec2(std::cos(angle), std::sin(angle));
    wave.length = kShapes[i].length;
    wave.amplitude = kShapes[i].amplitude;
    wave.phase = kShapes[i].phase;
    wave.number = 2.0f * std::numbers::pi_v<float> / wave.length;
    wave.frequency = std::sqrt(kGravity * wave.number);
  }
}

glm::vec3 OceanWaves::Offset(glm::vec2 rest, float time, float swell) const {
  glm::vec3 offset(0.0f);
  for (const Wave& wave : waves_) {
    float angle = wave.number * glm::dot(wave.direction, rest) -
                  wave.frequency * time + wave.phase;
    float amplitude = wave.amplitude * swell;
    float sideways = -kChoppiness * amplitude * std::sin(angle);
    offset +=
        glm::vec3(wave.direction.x * sideways, amplitude * std::cos(angle),
                  wave.direction.y * sideways);
  }
  return offset;
}

float OceanWaves::Height(glm::vec2 position, float time,
                         const WaterMap& map) const {
  // The point of the surface that is above the position now rests somewhere
  // else: found step by step (the waves are not steep, so it gets closer by
  // more than half with every step)
  glm::vec2 rest = position;
  glm::vec3 offset(0.0f);
  for (int i = 0; i < 6; ++i) {
    offset = Offset(rest, time, map.Swell(rest));
    rest = position - glm::vec2(offset.x, offset.z);
  }
  return Offset(rest, time, map.Swell(rest)).y;
}

float OceanWaves::GetMaxHeight() const {
  float height = 0.0f;
  for (const Wave& wave : waves_) {
    height += wave.amplitude;
  }
  return height;
}

}  // namespace bibo::world
