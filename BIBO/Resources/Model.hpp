#ifndef BIBO_RESOURCES_MODEL_HPP_
#define BIBO_RESOURCES_MODEL_HPP_
#include <assimp/scene.h>

#include <glm/glm.hpp>
#include <vector>

#include "Mesh.hpp"
#include "Shader.hpp"
#include "Texture.hpp"

namespace bibo {
namespace resources {
/**
 * The meshes of a node of a model file in the graphics memory. Based on
 * http://www.nexcius.net/2014/04/13/loading-meshes-using-assimp-in-opengl/ and
 * http://ogldev.atspace.co.uk/www/tutorial22/tutorial22.html
 */
class Model {
 public:
  /**
   * Copies the meshes of a node of the scene (or of the root node if node_name
   * is nullptr) and of its direct children to the graphics memory; the
   * transformations of the children are not applied. The scene is not needed
   * anymore afterwards. If the node does not exist, the model has no meshes.
   */
  Model(Shader* shader, const aiScene* scene, const char* node_name,
        Texture* texture);

  /**
   * @param result Global transformation of the node (its transformation
   * multiplied with the ones of all its parents)
   */
  static void TransformNode(aiMatrix4x4* result, const aiNode* node);
  glm::mat4 GetTransformation() const { return transformation_; }
  /**
   * Sphere around all vertices of the meshes (in model space), used for view
   * frustum culling
   */
  glm::vec3 GetBoundingSphereCenter() const { return bounding_sphere_center_; }
  float GetBoundingSphereRadius() const { return bounding_sphere_radius_; }
  void Draw(Shader* shader) const;

  std::vector<Mesh> meshes;

 private:
  void CreateMeshes(const Shader& shader, const aiScene& scene,
                    const aiNode& node, Texture* texture);
  void ComputeBoundingSphere();

  glm::mat4 transformation_ = glm::mat4(1.0f);
  glm::vec3 bounding_sphere_center_ = glm::vec3(0.0f);
  float bounding_sphere_radius_ = 0.0f;
};
}  // namespace resources
}  // namespace bibo

#endif  // BIBO_RESOURCES_MODEL_HPP_
