#include "EffectsRenderer.hpp"

#include <cstddef>

#include "../Render/RenderUtil.hpp"

namespace bibo::scene {

EffectsRenderer::EffectsRenderer()
    : shader_(std::make_unique<Shader>("Shader/particle.vert",
                                       "Shader/particle.frag")) {
  glBindVertexArray(vertex_array_);
  glBindBuffer(GL_ARRAY_BUFFER, instance_buffer_);
  const std::size_t offsets[] = {offsetof(Instance, position_size),
                                 offsetof(Instance, color_opacity),
                                 offsetof(Instance, shape_rotation_glow)};
  for (GLuint attribute = 0; attribute < 3; ++attribute) {
    // The offset into the buffer is passed as a pointer
    glVertexAttribPointer(attribute, 4, GL_FLOAT, GL_FALSE, sizeof(Instance),
                          reinterpret_cast<const void*>(offsets[attribute]));
    glEnableVertexAttribArray(attribute);
    glVertexAttribDivisor(attribute, 1);
  }
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void EffectsRenderer::Draw(const std::vector<Effects::Particle>& particles) {
  if (particles.empty()) {
    return;
  }
  instances_.clear();
  for (const Effects::Particle& particle : particles) {
    instances_.push_back({glm::vec4(particle.position, particle.GetSize()),
                          glm::vec4(particle.color, particle.GetOpacity()),
                          glm::vec4(static_cast<float>(particle.shape),
                                    particle.rotation, particle.glow, 0.0f)});
  }
  glBindBuffer(GL_ARRAY_BUFFER, instance_buffer_);
  // New memory, the graphics card may still read the ones of the last frame
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(instances_.size() * sizeof(Instance)),
               instances_.data(), GL_STREAM_DRAW);
  glBindBuffer(GL_ARRAY_BUFFER, 0);

  shader_->Enable();
  render::ScopedCapability blend(GL_BLEND, true),
      cull_face(GL_CULL_FACE, false);
  // The colors are multiplied with the opacity in the shader: what glows adds
  // to what is behind it
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  GLboolean depth_mask;
  glGetBooleanv(GL_DEPTH_WRITEMASK, &depth_mask);
  glDepthMask(GL_FALSE);
  glBindVertexArray(vertex_array_);
  glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4,
                        static_cast<GLsizei>(instances_.size()));
  glBindVertexArray(0);
  glDepthMask(depth_mask);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

}  // namespace bibo::scene
