#include "CreatureRenderer.hpp"

#include "../Render/RenderUtil.hpp"
#include "../Util/Math.hpp"

namespace bibo::scene {

CreatureRenderer::CreatureRenderer()
    : shader_(std::make_unique<Shader>("Shader/vegetation.vert",
                                       "Shader/vegetation.frag")),
      depth_shader_(std::make_unique<Shader>("Shader/vegetation_depth.vert",
                                             "Shader/depth_shader.frag")),
      parts_(kCreatureModelCount) {
  for (int m = 0; m < kCreatureModelCount; ++m) {
    meshes_.emplace_back(BuildCreatureModel(static_cast<CreatureModel>(m)));
  }
}

void CreatureRenderer::Clear() {
  for (std::vector<world::Instance>& list : parts_) {
    list.clear();
  }
  uploaded_ = false;
}

void CreatureRenderer::Add(CreatureModel model, glm::vec3 position,
                           glm::quat rotation, float scale) {
  world::Instance instance;
  instance.position_scale = glm::vec4(position, scale);
  glm::quat q = glm::normalize(rotation);
  instance.rotation = glm::vec4(q.x, q.y, q.z, q.w);
  instance.parameters = glm::vec4(0.0f);  // no tint
  parts_[static_cast<int>(model)].push_back(instance);
  uploaded_ = false;
}

void CreatureRenderer::AddSwimmer(CreatureModel body, CreatureModel tail,
                                  float joint, glm::vec3 position,
                                  glm::quat rotation, float bend, float scale) {
  Add(body, position, rotation, scale);
  Add(tail, position + rotation * glm::vec3(0.0f, 0.0f, joint * scale),
      rotation * glm::angleAxis(bend, math::kLeft), scale);
}

void CreatureRenderer::AddDolphin(glm::vec3 position, glm::quat rotation,
                                  float bend, float scale) {
  AddSwimmer(CreatureModel::kDolphin, CreatureModel::kDolphinTail,
             kDolphinTailJoint, position, rotation, bend, scale);
}

void CreatureRenderer::AddWhale(glm::vec3 position, glm::quat rotation,
                                float bend, float scale) {
  AddSwimmer(CreatureModel::kWhale, CreatureModel::kWhaleTail, kWhaleTailJoint,
             position, rotation, bend, scale);
}

std::size_t CreatureRenderer::GetPartCount() const {
  std::size_t count = 0;
  for (const std::vector<world::Instance>& list : parts_) {
    count += list.size();
  }
  return count;
}

void CreatureRenderer::Upload() {
  if (uploaded_) {
    return;
  }
  staging_.clear();
  firsts_.clear();
  for (const std::vector<world::Instance>& list : parts_) {
    firsts_.push_back(staging_.size());
    staging_.insert(staging_.end(), list.begin(), list.end());
  }
  if (!staging_.empty()) {
    glBindBuffer(GL_ARRAY_BUFFER, instance_buffer_);
    // New memory, the graphics card may still read the parts of the last frame
    glBufferData(GL_ARRAY_BUFFER, staging_.size() * sizeof(world::Instance),
                 staging_.data(), GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
  }
  uploaded_ = true;
}

void CreatureRenderer::DrawBatches(Shader& program) {
  Upload();
  program.Set("windAmplitude", 0.0f);
  program.Set("fadeDistances", glm::vec2(1e9f, 2e9f));
  for (int m = 0; m < kCreatureModelCount; ++m) {
    if (!parts_[m].empty()) {
      meshes_[m].Draw(instance_buffer_, firsts_[m], parts_[m].size());
    }
  }
}

void CreatureRenderer::Draw() {
  if (GetPartCount() == 0) {
    return;
  }
  // The fins are seen from both sides
  render::ScopedCapability cull_face(GL_CULL_FACE, false);
  shader_->Enable();
  DrawBatches(*shader_);
}

void CreatureRenderer::DrawShadow(const render::ShadowCascade& cascade) {
  if (GetPartCount() == 0) {
    return;
  }
  depth_shader_->Enable();
  depth_shader_->Set("lightSpaceMatrix", cascade.light_space);
  DrawBatches(*depth_shader_);
}

}  // namespace bibo::scene
