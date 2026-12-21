#include "FurDrawing.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace bibo::scene {

namespace {
const float kMinDetail = 0.12f;
// Shader storage buffers of bear_fur.vert
const GLuint kVertexBinding = 0, kColorBinding = 1, kStrandBinding = 2;

void EnableWithCamera(const Shader& shader, const BearRenderContext& context) {
  shader.Enable();
  shader.Set("view", context.view);
  shader.Set("projection", context.projection);
  shader.Set("worldEye", context.eye);
}

template <typename T>
void UploadStatic(GLenum target, GLuint buffer, const std::vector<T>& values) {
  glBindBuffer(target, buffer);
  glBufferData(target, static_cast<GLsizeiptr>(values.size() * sizeof(T)),
               values.data(), GL_STATIC_DRAW);
}
}  // namespace

SkinSurface::SkinSurface(const std::vector<glm::vec4>& colors,
                         const std::vector<float>& surfaces,
                         const std::vector<unsigned int>& indices)
    : index_count_(static_cast<GLsizei>(indices.size())) {
  UploadStatic(GL_ARRAY_BUFFER, color_buffer_, colors);
  UploadStatic(GL_ARRAY_BUFFER, surface_buffer_, surfaces);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(vertex_array_);
  UploadStatic(GL_ELEMENT_ARRAY_BUFFER, index_buffer_, indices);
  // Binding 0: the moved vertices (set by every Draw), 1: the colors, 2: the
  // surfaces
  glVertexAttribFormat(0, 3, GL_FLOAT, GL_FALSE,
                       offsetof(SkinVertex, position));
  glVertexAttribFormat(1, 3, GL_FLOAT, GL_FALSE, offsetof(SkinVertex, normal));
  glVertexAttribFormat(2, 4, GL_FLOAT, GL_FALSE, 0);
  glVertexAttribFormat(3, 1, GL_FLOAT, GL_FALSE, 0);
  const GLuint bindings[] = {0, 0, 1, 2};
  for (GLuint attribute = 0; attribute < 4; ++attribute) {
    glVertexAttribBinding(attribute, bindings[attribute]);
    glEnableVertexAttribArray(attribute);
  }
  glBindVertexBuffer(1, color_buffer_, 0, sizeof(glm::vec4));
  glBindVertexBuffer(2, surface_buffer_, 0, sizeof(float));
  glBindVertexArray(0);
}

void SkinSurface::Draw(GLuint vertices, GLintptr offset) const {
  glBindVertexArray(vertex_array_);
  glBindVertexBuffer(0, vertices, offset, sizeof(SkinVertex));
  glDrawElements(GL_TRIANGLES, index_count_, GL_UNSIGNED_INT, nullptr);
  glBindVertexArray(0);
}

StrandBuffer::StrandBuffer(const std::vector<fur::Strand>& strands)
    : count_(strands.size()) {
  UploadStatic(GL_SHADER_STORAGE_BUFFER, buffer_, strands);
  glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
}

FurShaders::FurShaders()
    : skin_("Shader/bear_skin.vert", "Shader/bear_skin.frag"),
      fur_("Shader/bear_fur.vert", "Shader/bear_fur.frag") {}

void FurShaders::EnableSkin(const BearRenderContext& context) const {
  EnableWithCamera(skin_, context);
}

float FurShaders::StrandDetail(float distance, float full_detail_distance) {
  return std::clamp(
      std::pow(full_detail_distance / std::max(distance, 0.01f), 2.0f),
      kMinDetail, 1.0f);
}

StrandPass::StrandPass(const FurShaders& shaders,
                       const BearRenderContext& context)
    : shader_(shaders.fur_),
      blend_(GL_BLEND, true),
      cull_face_(GL_CULL_FACE, false) {  // the ribbons face the camera anyway
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  EnableWithCamera(shader_, context);
  GLint viewport[4];
  glGetIntegerv(GL_VIEWPORT, viewport);
  shader_.Set("pixelSize",
              2.0f / (context.projection[1][1] *
                      static_cast<float>(std::max(viewport[3], 1))));
  shader_.Set("segments", kSegments);
  glBindVertexArray(shaders.vertex_array_);
}

StrandPass::~StrandPass() {
  glBindVertexArray(0);
  for (GLuint binding : {kVertexBinding, kColorBinding, kStrandBinding}) {
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, binding, 0);
  }
}

void StrandPass::SetSkin(const SkinSurface& surface, GLuint vertices,
                         GLintptr offset, std::size_t vertex_count) {
  glBindBufferRange(GL_SHADER_STORAGE_BUFFER, kVertexBinding, vertices, offset,
                    static_cast<GLsizeiptr>(vertex_count * sizeof(SkinVertex)));
  glBindBufferBase(GL_SHADER_STORAGE_BUFFER, kColorBinding,
                   surface.GetColorBuffer());
}

void StrandPass::Draw(const StrandBuffer& strands, float detail, float length,
                      float width, bool spines) {
  if (strands.IsEmpty()) {
    return;
  }
  shader_.Set("spines", spines);
  shader_.Set("maxFurLength", length);
  shader_.Set("strandWidth", width / std::sqrt(detail));
  glBindBufferBase(GL_SHADER_STORAGE_BUFFER, kStrandBinding,
                   strands.GetBuffer());
  auto count =
      static_cast<GLsizei>(static_cast<float>(strands.GetCount()) * detail);
  const GLsizei vertices_per_strand = 2 * (kSegments + 1) + 2;
  glDrawArrays(GL_TRIANGLE_STRIP, 0, std::max(count, 1) * vertices_per_strand);
}

}  // namespace bibo::scene
