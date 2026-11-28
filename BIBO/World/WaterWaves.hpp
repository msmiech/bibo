#ifndef BIBO_WORLD_WATERWAVES_HPP_
#define BIBO_WORLD_WATERWAVES_HPP_
#include <array>
#include <glm/glm.hpp>
#include <vector>

namespace bibo {
namespace world {
class WorldGenerator;

/**
 * Top view of the island for its water: how deep the water is and how much of
 * the swell of the open sea reaches a place (0: calm, e.g. the pools on the
 * track, 1: the open sea). A grid like the world map of the shaders (the same
 * texels, sampled the same way), so the waves of the game and the waves on the
 * screen are the same.
 */
class WaterMap {
 public:
  // Swell at the water line of the coast: the sea laps at the beach
  static constexpr float kLap = 0.09f;

  /**
   * The open sea everywhere, very deep
   */
  WaterMap() = default;
  /**
   * @param origin Corner of the map in the world (x, z), size: of its sides
   * @param resolution Texels per side
   * @param ground Height of the ground per texel (row by row along z)
   * @param swell Per texel, see SwellAt
   */
  WaterMap(glm::vec2 origin, float size, int resolution, float sea_level,
           std::vector<float> ground, std::vector<float> swell);

  /**
   * @return 0 (calm) to 1 (open sea), outside of the map like at its border
   */
  float Swell(glm::vec2 position) const;
  /**
   * @return How deep the calm water is, negative on land
   */
  float Depth(glm::vec2 position) const;
  const std::vector<float>& GetSwell() const { return swell_; }

  /**
   * How much swell reaches a place of the island: all of it where the sea is
   * deep (also at the foot of the cliffs), less on the side of the island that
   * the wind does not reach, little in shallow water (the waves never uncover
   * the sea floor) and none in the water inland.
   * @param ground_height Of the generator at the position
   * @param wind_direction Where the wind blows (normalized), the waves go with
   * it
   */
  static float SwellAt(const WorldGenerator& generator, glm::vec2 position,
                       float ground_height, glm::vec2 wind_direction);

 private:
  float Sample(const std::vector<float>& values, glm::vec2 position) const;

  glm::vec2 origin_ = glm::vec2(0.0f);
  float size_ = 1.0f;
  int resolution_ = 0;
  float sea_level_ = 0.0f;
  std::vector<float> ground_, swell_;
};

/**
 * The swell of the sea: a few trochoidal waves (Gerstner waves) of different
 * lengths that run with the wind. A point of the water surface moves in a
 * circle around where it rests, so the crests are sharper than the troughs.
 * The water shader (Shader/include/waves.glsl) computes the same waves from
 * the same numbers.
 */
class OceanWaves {
 public:
  static constexpr int kCount = 6;
  // How far the water moves sideways compared with up and down (1: circles)
  static constexpr float kChoppiness = 1.4f;

  struct Wave {
    glm::vec2 direction;  // where it runs (normalized)
    float length = 1.0f;  // from crest to crest
    float amplitude = 0.0f;
    float phase = 0.0f;
    float number = 0.0f;     // 2 pi / length
    float frequency = 0.0f;  // radians per second (deep water)
  };

  /**
   * @param wind_direction Where the wind blows (x, z)
   */
  explicit OceanWaves(glm::vec2 wind_direction);

  /**
   * @param rest Where a point of the surface is in calm water (x, z)
   * @param swell How high the waves are there (WaterMap::Swell)
   * @return Where the point is now, relative to its place in calm water
   */
  glm::vec3 Offset(glm::vec2 rest, float time, float swell) const;
  /**
   * @return Height of the water surface above the calm water at a position
   * (x, z)
   */
  float Height(glm::vec2 position, float time, const WaterMap& map) const;
  /**
   * @return The highest a wave can get in the open sea (all crests at once)
   */
  float GetMaxHeight() const;
  const std::array<Wave, kCount>& GetWaves() const { return waves_; }

 private:
  std::array<Wave, kCount> waves_;
};
}  // namespace world
}  // namespace bibo

#endif  // BIBO_WORLD_WATERWAVES_HPP_
