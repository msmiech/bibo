#include "Geometry.hpp"

#include <algorithm>

#include "../Util/Console.hpp"

namespace bibo::scene {

using glm::mat4;
using glm::vec3;
using glm::vec4;
using std::string;

Geometry::Geometry(mat4 matrix, Shader* shader, const aiScene* assimp_scene,
                   const char* node_name, Texture* texture,
                   Texture* normal_map_texture)
    : model_(shader, assimp_scene, node_name, texture),
      normal_map_(normal_map_texture),
      model_matrix(model_.GetTransformation() * matrix) {
  // The game uses the meshes (e.g. for the physics and the materials), it
  // cannot run without them
  if (model_.meshes.empty()) {
    util::FatalError(string("Could not load the node ") +
                     (node_name ? node_name : "(root)") + " of the model");
  }
}

void Geometry::Update() {
  if (!physics_world_ || physics_body_ == physics::kInvalidBody) return;
  model_matrix = physics_world_->GetTransform(physics_body_) * body_to_model_;
}

void Geometry::Draw(Shader* shader) const {
  shader->Set("model", model_matrix);
  shader->Set("materialLayer", material_layer);
  shader->Set("materialScale", material_scale);
  if (normal_map_) {
    normal_map_->Bind();
  }
  model_.Draw(shader);
}

bool Geometry::IsVisible(const ViewFrustum& frustum) const {
  vec3 center =
      vec3(model_matrix * vec4(model_.GetBoundingSphereCenter(), 1.0f));
  // The model matrix can scale the model (e.g. the terrain)
  float scale =
      std::max({length(vec3(model_matrix[0])), length(vec3(model_matrix[1])),
                length(vec3(model_matrix[2]))});
  return frustum.SphereInFrustum(center, model_.GetBoundingSphereRadius() *
                                             scale) != ViewFrustum::kOutside;
}

void Geometry::SetPhysicsBody(physics::PhysicsWorld* physics_world,
                              physics::BodyHandle body) {
  this->physics_world_ = physics_world;
  this->physics_body_ = body;
  body_to_model_ =
      physics_world && body != physics::kInvalidBody
          ? inverse(physics_world->GetTransform(body)) * model_matrix
          : mat4(1.0f);
}

}  // namespace bibo::scene
