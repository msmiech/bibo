#ifndef BIBO_WORLD_WATERRENDERER_HPP_
#define BIBO_WORLD_WATERRENDERER_HPP_
#include <GL/glew.h>

#include <glm/glm.hpp>
#include <memory>

#include "../Resources/Shader.hpp"

namespace bibo {
namespace world {
class OceanWaves;
class WaterRipples;

/**
 * The sea around the island (and the pools on the track, which are at the
 * same level): grids around the camera that the swell moves (WaterMesh,
 * OceanWaves) and a flat rim to the horizon, with the ripples around the bear
 * (WaterRipples) in a texture
 */
class WaterRenderer {
 public:
  /**
   * @param waves The swell (the shader computes the same waves)
   * @param low_detail Fewer triangles (software rendering)
   */
  WaterRenderer(const OceanWaves& waves, bool low_detail);
  ~WaterRenderer();
  WaterRenderer(const WaterRenderer&) = delete;
  WaterRenderer& operator=(const WaterRenderer&) = delete;

  /**
   * The ripples to draw: uploaded if they changed since the last call
   */
  void SetRipples(const WaterRipples& ripples);
  /**
   * @param transparent Blended with what is below (shallow water shows the
   * sand)
   * @param camera Position of the camera, the grids are around it
   */
  void Draw(bool transparent, glm::vec3 camera);
  /**
   * @return Triangles of the last draw
   */
  std::size_t GetDrawnTriangles() const { return drawn_triangles_; }

 private:
  std::unique_ptr<Shader> shader_;
  GLuint vertex_array_ = 0, index_buffer_ = 0, ripple_texture_ = 0;
  int cells_;  // per side of a level
  // In the index buffer: the grid without a hole, then with the hole at each
  // of its four places (index: offset x + 2 * offset z)
  std::size_t full_start_ = 0, full_count_ = 0;
  std::size_t ring_start_[4] = {}, ring_count_ = 0;
  int ripple_resolution_ = 0;
  unsigned ripple_version_ = 0;
  glm::vec3 ripple_area_ = glm::vec3(0.0f, 0.0f, 1.0f);
  std::size_t drawn_triangles_ = 0;
};

/**
 * Snow flakes falling around the camera
 */
class SnowRenderer {
 public:
  /**
   * @param flakes Number of flakes in the box around the camera
   */
  explicit SnowRenderer(int flakes);
  ~SnowRenderer();
  SnowRenderer(const SnowRenderer&) = delete;
  SnowRenderer& operator=(const SnowRenderer&) = delete;

  /**
   * @param wind_drift How far the wind has blown since the start
   * (Wind::GetDrift)
   */
  void Draw(glm::vec2 wind_drift);

 private:
  std::unique_ptr<Shader> shader_;
  GLuint vertex_array_ = 0;
  int flakes_;
};
}  // namespace world
}  // namespace bibo

#endif  // BIBO_WORLD_WATERRENDERER_HPP_
