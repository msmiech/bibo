#include "WaterRenderer.hpp"

#include <cstdint>
#include <vector>

#include "../Render/RenderUtil.hpp"
#include "WaterMesh.hpp"
#include "WaterRipples.hpp"
#include "WaterWaves.hpp"

namespace bibo::world {

namespace {
// The flat sea reaches this far from the camera
const float kWaterExtent = 2400.0f;
// The grids of the water surface: the cells of the first one, how many grids
// there are (each with cells twice as large) and their cells per side
const float kFinestCell = 0.5f;
const int kLevels = 5;
const int kCells = 128, kCellsLowDetail = 64;
// A wave moves the vertices where at least 4 cells fit into its length: up to
// this many of its lengths away per cell of a level, fading out up to twice as
// far (the last level is flat at its border, where the rim begins)
const float kWaveReachPerCell = 1.0f / 32.0f;
const float kSnowBoxWidth = 70.0f, kSnowBoxHeight = 40.0f;
const float kSnowFallSpeed = 1.1f;
}  // namespace

WaterRenderer::WaterRenderer(const OceanWaves& waves, bool low_detail)
    : shader_(
          std::make_unique<Shader>("Shader/water.vert", "Shader/water.frag")),
      cells_(low_detail ? kCellsLowDetail : kCells) {
  // The triangles of a level without a hole (the first one) and with the hole
  // for the level inside at each of its four places
  std::vector<std::uint32_t> indices =
      water_mesh::GridIndices(cells_, false, glm::ivec2(0));
  full_count_ = indices.size();
  for (int i = 0; i < 4; ++i) {
    std::vector<std::uint32_t> ring =
        water_mesh::GridIndices(cells_, true, glm::ivec2(i & 1, i >> 1));
    ring_start_[i] = indices.size();
    ring_count_ = ring.size();
    indices.insert(indices.end(), ring.begin(), ring.end());
  }
  glGenVertexArrays(1, &vertex_array_);
  glBindVertexArray(vertex_array_);
  glGenBuffers(1, &index_buffer_);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(indices.size() * sizeof(std::uint32_t)),
               indices.data(), GL_STATIC_DRAW);
  glBindVertexArray(0);

  // The swell: the same waves as the game computes
  GLfloat directions[OceanWaves::kCount * 4], shapes[OceanWaves::kCount * 4];
  for (int i = 0; i < OceanWaves::kCount; ++i) {
    const OceanWaves::Wave& wave = waves.GetWaves()[i];
    directions[i * 4] = wave.direction.x;
    directions[i * 4 + 1] = wave.direction.y;
    directions[i * 4 + 2] = wave.number;
    directions[i * 4 + 3] = wave.frequency;
    shapes[i * 4] = wave.amplitude;
    shapes[i * 4 + 1] = wave.phase;
    shapes[i * 4 + 2] = wave.length;
    shapes[i * 4 + 3] = 0.0f;
  }
  shader_->Enable();
  glUniform4fv(shader_->GetUniformLocation("waveDirections"),
               OceanWaves::kCount, directions);
  glUniform4fv(shader_->GetUniformLocation("waveShapes"), OceanWaves::kCount,
               shapes);
  glUniform1f(shader_->GetUniformLocation("choppiness"),
              OceanWaves::kChoppiness);
  float reach = kWaveReachPerCell * static_cast<float>(cells_);
  glUniform2f(shader_->GetUniformLocation("geometryDetail"), reach,
              2.0f * reach);
  glUniform1i(shader_->GetUniformLocation("gridCells"), cells_);
  glUniform1f(shader_->GetUniformLocation("extent"), kWaterExtent);

  // Calm water until there are ripples
  glGenTextures(1, &ripple_texture_);
  glBindTexture(GL_TEXTURE_2D, ripple_texture_);
  const GLfloat calm = 0.0f;
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, 1, 1, 0, GL_RED, GL_FLOAT, &calm);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);
}

WaterRenderer::~WaterRenderer() {
  glDeleteTextures(1, &ripple_texture_);
  glDeleteBuffers(1, &index_buffer_);
  glDeleteVertexArrays(1, &vertex_array_);
}

void WaterRenderer::SetRipples(const WaterRipples& ripples) {
  ripple_area_ = glm::vec3(ripples.GetOrigin(), ripples.GetSize());
  int resolution = ripples.GetResolution();
  if (resolution == ripple_resolution_ &&
      ripples.GetVersion() == ripple_version_) {
    return;
  }
  // Rows of floats: any alignment of the rows fits
  glBindTexture(GL_TEXTURE_2D, ripple_texture_);
  if (resolution != ripple_resolution_) {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, resolution, resolution, 0, GL_RED,
                 GL_FLOAT, ripples.GetHeights().data());
  } else {
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, resolution, resolution, GL_RED,
                    GL_FLOAT, ripples.GetHeights().data());
  }
  glBindTexture(GL_TEXTURE_2D, 0);
  ripple_resolution_ = resolution;
  ripple_version_ = ripples.GetVersion();
}

void WaterRenderer::Draw(bool transparent, glm::vec3 camera) {
  shader_->Enable();
  glUniform1i(shader_->GetUniformLocation("transparent"), transparent);
  glUniform3f(shader_->GetUniformLocation("rippleArea"), ripple_area_.x,
              ripple_area_.y, ripple_area_.z);
  glActiveTexture(GL_TEXTURE0 + render::texture_unit::kWaterRipples);
  glBindTexture(GL_TEXTURE_2D, ripple_texture_);
  glActiveTexture(GL_TEXTURE0);
  GLboolean blend = glIsEnabled(GL_BLEND),
            cull_face = glIsEnabled(GL_CULL_FACE);
  if (transparent) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  }
  glDisable(GL_CULL_FACE);  // also seen from below (from under the water)
  glBindVertexArray(vertex_array_);

  // The levels around the camera, each with the hole where the one inside is
  GLint center_location = shader_->GetUniformLocation("levelCenter");
  GLint cell_location = shader_->GetUniformLocation("cellSize");
  GLint rim_location = shader_->GetUniformLocation("rim");
  glUniform1i(rim_location, GL_FALSE);
  std::vector<water_mesh::Level> levels = water_mesh::PlaceLevels(
      glm::vec2(camera.x, camera.z), kFinestCell, kLevels);
  drawn_triangles_ = 0;
  for (std::size_t i = 0; i < levels.size(); ++i) {
    const water_mesh::Level& level = levels[i];
    glUniform2f(center_location, level.center.x, level.center.y);
    glUniform1f(cell_location, level.cell_size);
    std::size_t start = full_start_, count = full_count_;
    if (i > 0) {
      start = ring_start_[level.hole_offset.x + 2 * level.hole_offset.y];
      count = ring_count_;
    }
    // Where the indices begin in the buffer (bytes), passed as a pointer
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(count), GL_UNSIGNED_INT,
                   reinterpret_cast<const void*>(static_cast<std::uintptr_t>(
                       start * sizeof(std::uint32_t))));
    drawn_triangles_ += count / 3;
  }
  // The flat sea from the border of the last level to the horizon: a strip
  // around it (the uniforms of the last level are still set)
  glUniform1i(rim_location, GL_TRUE);
  GLsizei rim_vertices = 2 * (2 * cells_ + 1);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, rim_vertices);
  drawn_triangles_ += static_cast<std::size_t>(rim_vertices) - 2;

  glBindVertexArray(0);
  blend ? glEnable(GL_BLEND) : glDisable(GL_BLEND);
  cull_face ? glEnable(GL_CULL_FACE) : glDisable(GL_CULL_FACE);
}

SnowRenderer::SnowRenderer(int flakes)
    : shader_(std::make_unique<Shader>("Shader/snow.vert", "Shader/snow.frag")),
      flakes_(flakes) {
  glGenVertexArrays(1, &vertex_array_);
}

SnowRenderer::~SnowRenderer() { glDeleteVertexArrays(1, &vertex_array_); }

void SnowRenderer::Draw(glm::vec2 wind_drift) {
  if (flakes_ <= 0) {
    return;
  }
  shader_->Enable();
  glUniform3f(shader_->GetUniformLocation("boxSize"), kSnowBoxWidth,
              kSnowBoxHeight, kSnowBoxWidth);
  glUniform1f(shader_->GetUniformLocation("fallSpeed"), kSnowFallSpeed);
  glUniform2f(shader_->GetUniformLocation("windDrift"), wind_drift.x,
              wind_drift.y);
  GLboolean blend = glIsEnabled(GL_BLEND),
            cull_face = glIsEnabled(GL_CULL_FACE);
  GLboolean depth_mask;
  glGetBooleanv(GL_DEPTH_WRITEMASK, &depth_mask);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDisable(GL_CULL_FACE);
  glDepthMask(GL_FALSE);
  glBindVertexArray(vertex_array_);
  glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, flakes_);
  glBindVertexArray(0);
  glDepthMask(depth_mask);
  blend ? glEnable(GL_BLEND) : glDisable(GL_BLEND);
  cull_face ? glEnable(GL_CULL_FACE) : glDisable(GL_CULL_FACE);
}

}  // namespace bibo::world
