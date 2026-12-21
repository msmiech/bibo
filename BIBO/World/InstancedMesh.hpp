#ifndef BIBO_WORLD_INSTANCEDMESH_HPP_
#define BIBO_WORLD_INSTANCEDMESH_HPP_
#include <GL/glew.h>

#include <cstddef>

#include "../Render/GlObject.hpp"
#include "VegetationMeshes.hpp"

namespace bibo {
namespace world {
/**
 * A mesh in the graphics memory that is drawn many times with one call: the
 * plants and stones (VegetationRenderer) and the parts of the animals
 * (scene::CreatureRenderer). The shaders get the attributes of
 * Shader/include/vegetation.glsl.
 */
class InstancedMesh {
 public:
  explicit InstancedMesh(const VegetationMesh& mesh);

  /**
   * Draws the mesh once for every one of count instances
   * @param instances Buffer of world::Instance
   * @param first Index of the first instance in the buffer
   */
  void Draw(GLuint instances, std::size_t first, std::size_t count) const;
  float GetRadius() const { return radius_; }

 private:
  render::GlVertexArray vertex_array_;
  render::GlBuffer vertex_buffer_, index_buffer_;
  GLsizei index_count_;
  float radius_;
};
}  // namespace world
}  // namespace bibo

#endif  // BIBO_WORLD_INSTANCEDMESH_HPP_
