#ifndef BIBO_WORLD_GROUNDFOGRENDERER_HPP_
#define BIBO_WORLD_GROUNDFOGRENDERER_HPP_
#include <GL/glew.h>

#include <glm/glm.hpp>
#include <memory>

#include "../Render/RenderUtil.hpp"
#include "../Resources/Shader.hpp"
#include "GroundFog.hpp"

namespace bibo {
namespace world {
/**
 * Simulates the field of the stirred up ground fog around the bear on the
 * graphics card (Shader/ground_fog_field.frag): a small texture (RGBA16F,
 * GroundFog::kFieldTexels per side) with the velocity of the fog (xz), how
 * much of it is pushed away and how much it is churned. Every step it is
 * carried along by its velocity (semi-Lagrangian), spreads to its neighbors,
 * slows down and flows back in; the bodies push it away and drag it along.
 * Two textures take turns (the last state and the new one). Needs an OpenGL
 * context.
 */
class GroundFogRenderer {
 public:
  GroundFogRenderer();
  ~GroundFogRenderer();
  GroundFogRenderer(const GroundFogRenderer&) = delete;
  GroundFogRenderer& operator=(const GroundFogRenderer&) = delete;

  /**
   * Advances the field by the time the fog has to catch up (nothing if no time
   * passed, e.g. in the pause menu). The frame uniforms must be bound (the
   * layer of the fog, the world map transform).
   * @param fog_top Texture (R32F) of the height of the top of the fog, with the
   * same view of the island as the world map
   */
  void Step(GroundFog& fog, GLuint fog_top);
  /**
   * Binds the field to its texture unit (render::texture_unit::kGroundFogField)
   */
  void Bind() const;
  GLuint GetFieldTexture() const { return textures_[current_]; }

 private:
  std::unique_ptr<Shader> shader_;
  GLuint textures_[2] = {}, framebuffers_[2] = {};
  int current_ = 0;
  // Where the field in the current texture is
  glm::vec2 origin_ = glm::vec2(0.0f);
  render::FullscreenTriangle triangle_;
};
}  // namespace world
}  // namespace bibo

#endif  // BIBO_WORLD_GROUNDFOGRENDERER_HPP_
