#ifndef BIBO_RESOURCES_MESH_HPP_
#define BIBO_RESOURCES_MESH_HPP_
#include <assimp/mesh.h>

#include <array>
#include <glm/glm.hpp>
#include <vector>

#include "../Render/GlObject.hpp"
#include "Shader.hpp"
#include "Texture.hpp"

namespace bibo {
namespace resources {
struct Material {  // with default values
  glm::vec3 diffuse = glm::vec3(0.7f, 0.8f, 0.6f);
  float shininess = 32.0f;
};

/**
 * A mesh of a Model in the graphics memory
 */
class Mesh {
 public:
  /**
   * @param shader Has the vertex attributes position, normal, uv, tangentIN and
   * bitangentIN (all but the position are optional)
   * @param texture nullptr: without texture
   */
  Mesh(const Shader& shader, const aiMesh& mesh, const Material& material,
       Texture* texture);
  void Draw(const Shader& shader) const;

  // One entry per vertex, empty if the mesh in the file does not have it
  std::vector<glm::vec3> vertices;
  std::vector<glm::vec3> normals;
  std::vector<glm::vec2> tex_coords;
  std::vector<glm::vec3> tangents;
  std::vector<glm::vec3> bitangents;
  std::vector<GLuint> indices;  // 3 per triangle

 private:
  render::GlVertexArray vertex_array_;
  std::array<render::GlBuffer, 5> attribute_buffers_;
  render::GlBuffer index_buffer_;
  Material material_;
  Texture* texture_;
};
}  // namespace resources
}  // namespace bibo

#endif  // BIBO_RESOURCES_MESH_HPP_
