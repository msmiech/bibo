#include "BearRenderer.hpp"

namespace bibo::scene {

namespace {
// Up to this distance from the camera all strands are drawn
const float kFullDetailDistance = 14.0f;
const std::uint32_t kStrandSeed = 1234;
}  // namespace

BearRenderer::BearRenderer(const FurShaders& shaders,
                           const resources::SkinnedModel& model,
                           std::size_t strand_count)
    : shaders_(shaders),
      surface_(model.colors, model.surfaces, model.indices),
      strands_(
          fur::GenerateStrands(model.positions, model.colors,
                               model.Triangles(resources::SkinnedModel::kFur),
                               strand_count, kStrandSeed)),
      vertices_(model.positions.size()) {}

void BearRenderer::Upload(const std::vector<glm::vec3>& positions,
                          const std::vector<glm::vec3>& normals,
                          const std::vector<glm::vec3>& fur_offsets,
                          const std::vector<glm::vec3>& comb_directions) {
  for (std::size_t i = 0; i < vertices_.size(); ++i) {
    vertices_[i] = {
        glm::vec4(positions[i], 1.0f), glm::vec4(normals[i], 0.0f),
        glm::vec4(i < fur_offsets.size() ? fur_offsets[i] : glm::vec3(0.0f),
                  0.0f),
        glm::vec4(i < comb_directions.size() ? comb_directions[i] : normals[i],
                  0.0f)};
  }
  glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer_);
  // New memory: the graphics card may still draw the previous frame
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(vertices_.size() * sizeof(SkinVertex)),
               vertices_.data(), GL_STREAM_DRAW);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void BearRenderer::DrawSurface(Shader* shader) {
  shader->Set("model", glm::mat4(1.0f));  // the vertices are in world space
  surface_.Draw(vertex_buffer_);
}

void BearRenderer::DrawShaded(const BearRenderContext& context,
                              glm::vec3 center) {
  shaders_.EnableSkin(context);
  surface_.Draw(vertex_buffer_);

  StrandPass pass(shaders_, context);
  pass.SetSkin(surface_, vertex_buffer_, 0, vertices_.size());
  pass.Draw(strands_,
            FurShaders::StrandDetail(glm::distance(context.eye, center),
                                     kFullDetailDistance),
            max_fur_length_, fur::kStrandWidth);
}

}  // namespace bibo::scene
