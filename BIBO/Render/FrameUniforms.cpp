#include "FrameUniforms.hpp"

namespace bibo::render {

FrameUniformBuffer::FrameUniformBuffer() {
  glBindBuffer(GL_UNIFORM_BUFFER, buffer_);
  glBufferData(GL_UNIFORM_BUFFER, sizeof(FrameUniforms), nullptr,
               GL_DYNAMIC_DRAW);
  glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

void FrameUniformBuffer::Upload(const FrameUniforms& uniforms) {
  glBindBuffer(GL_UNIFORM_BUFFER, buffer_);
  glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(FrameUniforms), &uniforms);
  glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

void FrameUniformBuffer::Bind() const {
  glBindBufferBase(GL_UNIFORM_BUFFER, kBinding, buffer_);
}

}  // namespace bibo::render
