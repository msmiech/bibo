#include "GroundFogRenderer.hpp"

#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <vector>

namespace bibo::world {

GroundFogRenderer::GroundFogRenderer()
    : shader_(std::make_unique<Shader>("Shader/fullscreen.vert",
                                       "Shader/ground_fog_field.frag")) {
  const int size = GroundFog::kFieldTexels;
  glGenTextures(2, textures_);
  glGenFramebuffers(2, framebuffers_);
  for (int i = 0; i < 2; ++i) {
    glBindTexture(GL_TEXTURE_2D, textures_[i]);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA16F, size, size);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    // Outside of the field the fog is calm (the border color is 0)
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float border[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[i]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           textures_[i], 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
      std::cerr << "ERROR: Ground fog framebuffer not complete!" << std::endl;
    }
    // glClearBufferfv reads four components
    const float calm[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    glClearBufferfv(GL_COLOR, 0, calm);
  }
  glBindTexture(GL_TEXTURE_2D, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

GroundFogRenderer::~GroundFogRenderer() {
  glDeleteFramebuffers(2, framebuffers_);
  glDeleteTextures(2, textures_);
}

void GroundFogRenderer::Step(GroundFog& fog, GLuint world_map) {
  float time_delta = fog.TakeStepTime();
  if (time_delta <= 0.0f) {
    return;
  }
  render::StateGuard state;
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  GLint polygon_mode[2];
  glGetIntegerv(GL_POLYGON_MODE, polygon_mode);
  glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

  int previous = current_;
  current_ = 1 - current_;
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffers_[current_]);
  const GLenum draw_buffer = GL_COLOR_ATTACHMENT0;
  glDrawBuffers(1, &draw_buffer);
  glViewport(0, 0, GroundFog::kFieldTexels, GroundFog::kFieldTexels);
  shader_->Enable();
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, textures_[previous]);
  glActiveTexture(GL_TEXTURE0 + render::texture_unit::kWorldMap);
  glBindTexture(GL_TEXTURE_2D, world_map);

  glm::vec2 origin = fog.GetFieldOrigin();
  glUniform4f(shader_->GetUniformLocation("field"), origin.x, origin.y,
              GroundFog::kFieldExtent, 1.0f / GroundFog::kFieldExtent);
  glUniform2f(shader_->GetUniformLocation("previousOrigin"), origin_.x,
              origin_.y);
  glUniform1f(shader_->GetUniformLocation("timeDelta"), time_delta);
  const std::vector<GroundFog::Stirrer>& stirrers = fog.GetStirrers();
  std::vector<glm::vec4> bodies, motions;
  for (const GroundFog::Stirrer& stirrer : stirrers) {
    bodies.emplace_back(stirrer.center, stirrer.radius);
    motions.emplace_back(stirrer.velocity, 0.0f, 0.0f);
  }
  auto count = static_cast<GLsizei>(bodies.size());
  glUniform1i(shader_->GetUniformLocation("bodyCount"), count);
  if (count > 0) {
    glUniform4fv(shader_->GetUniformLocation("bodies"), count,
                 glm::value_ptr(bodies[0]));
    glUniform4fv(shader_->GetUniformLocation("bodyMotions"), count,
                 glm::value_ptr(motions[0]));
  }
  triangle_.Draw();
  origin_ = origin;

  glBindTexture(GL_TEXTURE_2D, 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glPolygonMode(GL_FRONT_AND_BACK, static_cast<GLenum>(polygon_mode[0]));
}

void GroundFogRenderer::Bind() const {
  glActiveTexture(GL_TEXTURE0 + render::texture_unit::kGroundFogField);
  glBindTexture(GL_TEXTURE_2D, textures_[current_]);
  glActiveTexture(GL_TEXTURE0);
}

}  // namespace bibo::world
