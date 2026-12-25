#ifndef BIBO_SCENE_EFFECTSRENDERER_HPP_
#define BIBO_SCENE_EFFECTSRENDERER_HPP_
#include <GL/glew.h>

#include <glm/glm.hpp>
#include <memory>
#include <vector>

#include "../Render/GlObject.hpp"
#include "../Resources/Shader.hpp"
#include "Effects.hpp"

namespace bibo {
namespace scene {
/**
 * Draws the particles of the Effects with one instanced draw call: squares that
 * face the camera (or lie on the ground), the fragment shader draws their
 * shapes. Needs an OpenGL context.
 */
class EffectsRenderer {
 public:
  EffectsRenderer();

  /**
   * After everything else (also the water): blended, tested against the depth
   * but not written to it. The textures of the world must be bound
   * (World::DrawTransparent).
   */
  void Draw(const std::vector<Effects::Particle>& particles);

 private:
  /**
   * A particle in the instance buffer
   */
  struct Instance {
    glm::vec4 position_size;
    glm::vec4 color_opacity;
    glm::vec4 shape_rotation_glow;  // w: unused
  };

  std::unique_ptr<Shader> shader_;
  render::GlVertexArray vertex_array_;
  render::GlBuffer instance_buffer_;
  std::vector<Instance> instances_;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_EFFECTSRENDERER_HPP_
