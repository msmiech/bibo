#include "Model.hpp"

#include <assimp/cimport.h>
#include <assimp/material.h>

#include <algorithm>
#include <cstdio>
#include <limits>

#include "../Util/Util.hpp"

namespace bibo::resources {

using glm::vec3;
using std::numeric_limits;

Model::Model(Shader* shader, const aiScene* scene, const char* node_name,
             Texture* texture) {
  const aiNode* node = scene->mRootNode;
  if (!node) {
    printf("There is no root node!");
    return;
  }
  if (node_name) {
    node = node->FindNode(node_name);
    if (!node) {
      printf("Could not find/load node: %s\n", node_name);
      return;
    }
  }

  aiMatrix4x4 transformation;
  TransformNode(&transformation, node);
  transformation_ = util::ConvertMatrix(transformation);

  CreateMeshes(*shader, *scene, *node, texture);
  ComputeBoundingSphere();
}

void Model::ComputeBoundingSphere() {
  vec3 minimum(numeric_limits<float>::max());
  vec3 maximum(numeric_limits<float>::lowest());
  for (const Mesh& mesh : meshes) {
    for (const vec3& vertex : mesh.vertices) {
      minimum = glm::min(minimum, vertex);
      maximum = glm::max(maximum, vertex);
    }
  }
  if (minimum.x > maximum.x) {
    return;  // no vertices
  }

  bounding_sphere_center_ = 0.5f * (minimum + maximum);
  for (const Mesh& mesh : meshes) {
    for (const vec3& vertex : mesh.vertices) {
      bounding_sphere_radius_ =
          std::max(bounding_sphere_radius_,
                   glm::distance(bounding_sphere_center_, vertex));
    }
  }
}

namespace {
/**
 * The material of a mesh (the default one if the scene has no materials)
 */
Material MaterialOf(const aiScene& scene, const aiMesh& mesh) {
  Material material;
  aiColor4D diffuse;
  if (mesh.mMaterialIndex < scene.mNumMaterials &&
      aiGetMaterialColor(scene.mMaterials[mesh.mMaterialIndex],
                         AI_MATKEY_COLOR_DIFFUSE, &diffuse) == AI_SUCCESS) {
    material.diffuse = vec3(diffuse.r, diffuse.g, diffuse.b);
  }
  return material;
}
}  // namespace

void Model::CreateMeshes(const Shader& shader, const aiScene& scene,
                         const aiNode& node, Texture* texture) {
  // The meshes of the node itself and of its direct children (e.g. the objects
  // of the scene below its root node)
  auto add = [&](const aiNode& owner) {
    for (unsigned int i = 0; i < owner.mNumMeshes; ++i) {
      const aiMesh& mesh = *scene.mMeshes[owner.mMeshes[i]];
      meshes.emplace_back(shader, mesh, MaterialOf(scene, mesh), texture);
    }
  };
  add(node);
  for (unsigned int i = 0; i < node.mNumChildren; ++i) {
    add(*node.mChildren[i]);
  }
}

void Model::Draw(Shader* shader) const {
  for (const Mesh& mesh : meshes) {
    mesh.Draw(*shader);
  }
}

// From
// http://gamedev.stackexchange.com/questions/87239/how-to-properly-transform-vertices-for-a-model-loaded-using-assimp
void Model::TransformNode(aiMatrix4x4* result, const aiNode* node) {
  if (node->mParent) {
    TransformNode(result, node->mParent);
    aiMultiplyMatrix4(result, &node->mTransformation);
  } else {
    *result = node->mTransformation;
  }
}

}  // namespace bibo::resources
