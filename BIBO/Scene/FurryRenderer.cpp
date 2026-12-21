#include "FurryRenderer.hpp"

#include <algorithm>
#include <utility>

#include "../Util/FramePool.hpp"
#include "Fur.hpp"

namespace bibo::scene {

namespace {
// Vertices per range of a thread when the vertices of the animals are moved (a
// hedgehog has about 5000)
const std::size_t kMinMoveRange = 1024;
// Up to this distance from the camera all strands are drawn
const float kFullDetailDistance = 24.0f;

std::vector<fur::Strand> Grow(const FurryModel& model,
                              const std::vector<unsigned int>& triangles,
                              std::size_t count, std::uint32_t seed) {
  if (count == 0 || triangles.empty()) {
    return {};
  }
  return fur::GenerateStrands(model.positions, model.colors, triangles, count,
                              seed);
}

/**
 * @return Vertices per animal, so that every one begins where a shader storage
 * buffer may begin (the fur shader reads the vertices of one animal)
 */
std::size_t AlignedBlock(std::size_t vertex_count) {
  GLint alignment = 256;
  glGetIntegerv(GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT, &alignment);
  // Of a power of two, like the size of a vertex
  std::size_t step = std::max<std::size_t>(
      static_cast<std::size_t>(std::max(alignment, 1)) / sizeof(SkinVertex), 1);
  return (vertex_count + step - 1) / step * step;
}
}  // namespace

FurryRenderer::FurryRenderer(const FurShaders& shaders, FurryModel furry_model,
                             std::size_t count, const Strands& strands,
                             const Bounds& bounds)
    : shaders_(shaders),
      model_(std::move(furry_model)),
      count_(count),
      vertex_count_(model_.positions.size()),
      strands_(strands),
      bounds_(bounds),
      surface_(model_.colors, model_.surfaces, model_.indices),
      fur_buffer_(Grow(model_, model_.fur_triangles, strands.fur_count,
                       strands.fur_seed)),
      spine_buffer_(Grow(model_, model_.spine_triangles, strands.spine_count,
                         strands.spine_seed)),
      block_size_(AlignedBlock(vertex_count_)),
      vertices_(count * block_size_),
      poses_(count),
      centers_(count, glm::vec3(0.0f)),
      radii_(count, bounds.radius) {
  glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer_);
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(vertices_.size() * sizeof(SkinVertex)),
               nullptr, GL_STREAM_DRAW);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void FurryRenderer::SetPose(std::size_t index,
                            const std::vector<glm::mat4>& parts,
                            float bristle) {
  if (index >= count_ || parts.empty()) {
    return;
  }
  Pose& pose = poses_[index];
  bool was_hidden = pose.hidden;
  pose.hidden = false;
  // An animal that did not move keeps its vertices
  if (!was_hidden && pose.bristle == bristle && pose.parts == parts) {
    return;
  }
  // The vertices are only moved when the animal is drawn (it may be out of
  // view, and the scene may be updated more often than drawn)
  pose.parts = parts;
  pose.bristle = bristle;
  pose.stale = true;
  radii_[index] = bounds_.radius * glm::length(glm::vec3(parts[0][0]));
  centers_[index] = glm::vec3(parts[0] * glm::vec4(bounds_.center, 1.0f));
}

void FurryRenderer::SetHidden(std::size_t index) {
  if (index < count_) {
    poses_[index].hidden = true;
  }
}

int FurryRenderer::TakeMovedCount() {
  int count = moved_count_;
  moved_count_ = 0;
  return count;
}

void FurryRenderer::MoveVertices(std::size_t index, std::size_t begin,
                                 std::size_t end) {
  const Pose& pose = poses_[index];
  std::vector<glm::mat3> rotations(pose.parts.begin(), pose.parts.end());
  SkinVertex* block = &vertices_[index * block_size_];
  for (std::size_t v = begin; v < end; ++v) {
    std::size_t part = static_cast<std::size_t>(model_.parts[v]);
    part = part < pose.parts.size() ? part : 0;
    const glm::mat3& rotation = rotations[part];
    glm::vec3 normal = glm::normalize(rotation * model_.normals[v]);
    SkinVertex& vertex = block[v];
    vertex.position = pose.parts[part] * glm::vec4(model_.positions[v], 1.0f);
    vertex.normal = glm::vec4(normal, 0.0f);
    // Spines stand up (e.g. a startled hedgehog)
    vertex.bend = glm::vec4(
        model_.spines[v] ? normal * (0.9f * pose.bristle) : glm::vec3(0.0f),
        0.0f);
    vertex.comb = glm::vec4(glm::normalize(rotation * model_.combs[v]), 0.0f);
  }
}

void FurryRenderer::Upload(const std::vector<std::size_t>& drawn) {
  std::vector<std::size_t> moved;
  for (std::size_t i : drawn) {
    if (poses_[i].stale) {
      poses_[i].stale = false;
      ++moved_count_;
      moved.push_back(i);
    }
  }
  // The vertices of all moved animals in a row, split into a few ranges for
  // the threads (each vertex is written by one of them)
  const std::size_t n = vertex_count_;
  util::FramePool::Shared().ParallelFor(
      moved.size() * n, kMinMoveRange, [&](std::size_t begin, std::size_t end) {
        for (std::size_t k = begin / n; k * n < end; ++k) {
          MoveVertices(moved[k], std::max(begin, k * n) - k * n,
                       std::min(end, (k + 1) * n) - k * n);
        }
      });
  if (moved.empty()) {
    return;
  }
  glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer_);
  if (moved.size() * 2 > count_) {
    // Most of them: everything at once. Orphaning: new memory while the
    // graphics card may still draw the last frame (the blocks of the animals
    // that were not moved keep what they had)
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(vertices_.size() * sizeof(SkinVertex)),
                 vertices_.data(), GL_STREAM_DRAW);
  } else {
    // A few: only their blocks
    for (std::size_t i : moved) {
      glBufferSubData(
          GL_ARRAY_BUFFER, OffsetOf(i),
          static_cast<GLsizeiptr>(vertex_count_ * sizeof(SkinVertex)),
          &vertices_[i * block_size_]);
    }
  }
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void FurryRenderer::DrawShadow(Shader* shader,
                               const render::ShadowCascade& cascade,
                               const ViewFrustum& frustum, glm::vec3 eye) {
  std::vector<std::size_t> casters;
  for (std::size_t i = 0; i < count_; ++i) {
    if (poses_[i].hidden) {
      continue;
    }
    float distance = glm::distance(eye, centers_[i]);
    float reach = kShadowReach * radii_[i];
    // The map is for what the camera sees between two depths. A shadow in the
    // view is at most as deep as the animal is far away, and at least half as
    // deep (at the edge of a wide view)
    bool in_slice = distance - reach < cascade.split_far &&
                    0.5f * distance + reach > cascade.split_near;
    if (distance < kShadowDistance && in_slice &&
        frustum.SphereInFrustum(centers_[i], reach) != ViewFrustum::kOutside &&
        cascade.Contains(centers_[i], radii_[i])) {
      casters.push_back(i);
    }
  }
  if (casters.empty()) {
    return;
  }
  Upload(casters);
  shader->Set("model", glm::mat4(1.0f));  // the vertices are in world space
  for (std::size_t i : casters) {
    surface_.Draw(vertex_buffer_, OffsetOf(i));
  }
}

void FurryRenderer::DrawShaded(const BearRenderContext& context,
                               const ViewFrustum& frustum) {
  std::vector<std::size_t> visible;
  for (std::size_t i = 0; i < count_; ++i) {
    if (!poses_[i].hidden &&
        glm::distance(context.eye, centers_[i]) < kDrawDistance &&
        frustum.SphereInFrustum(centers_[i], radii_[i]) !=
            ViewFrustum::kOutside) {
      visible.push_back(i);
    }
  }
  drawn_count_ = static_cast<int>(visible.size());
  if (visible.empty()) {
    return;
  }
  Upload(visible);
  shaders_.EnableSkin(context);
  for (std::size_t i : visible) {
    surface_.Draw(vertex_buffer_, OffsetOf(i));
  }

  StrandPass pass(shaders_, context);
  for (std::size_t i : visible) {
    float distance = glm::distance(context.eye, centers_[i]);
    if (distance > kFurDistance) {
      continue;  // only its skin
    }
    float detail = FurShaders::StrandDetail(distance, kFullDetailDistance);
    pass.SetSkin(surface_, vertex_buffer_, OffsetOf(i), vertex_count_);
    // The fur first, the spines lie on it
    pass.Draw(fur_buffer_, detail, fur::kMaxLength, fur::kStrandWidth);
    pass.Draw(spine_buffer_, detail, strands_.spine_length,
              strands_.spine_width, true);
  }
}

}  // namespace bibo::scene
