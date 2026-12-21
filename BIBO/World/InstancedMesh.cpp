#include "InstancedMesh.hpp"

#include "Vegetation.hpp"

namespace bibo::world {

namespace {
// Of the vertex buffers of the vertex array
const GLuint kVertices = 0, kInstances = 1;

void SetAttribute(GLuint attribute, GLuint buffer, GLint size, GLenum type,
                  std::size_t offset) {
  // Bytes are colors from 0 to 1
  glVertexAttribFormat(attribute, size, type, type == GL_UNSIGNED_BYTE,
                       static_cast<GLuint>(offset));
  glVertexAttribBinding(attribute, buffer);
  glEnableVertexAttribArray(attribute);
}
}  // namespace

InstancedMesh::InstancedMesh(const VegetationMesh& mesh)
    : index_count_(static_cast<GLsizei>(mesh.indices.size())),
      radius_(mesh.radius) {
  glBindVertexArray(vertex_array_);
  glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer_);
  glBufferData(
      GL_ARRAY_BUFFER,
      static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(VegetationVertex)),
      mesh.vertices.data(), GL_STATIC_DRAW);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_);
  glBufferData(
      GL_ELEMENT_ARRAY_BUFFER,
      static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(std::uint32_t)),
      mesh.indices.data(), GL_STATIC_DRAW);

  glBindVertexBuffer(kVertices, vertex_buffer_, 0, sizeof(VegetationVertex));
  SetAttribute(0, kVertices, 3, GL_FLOAT, offsetof(VegetationVertex, position));
  SetAttribute(1, kVertices, 3, GL_FLOAT, offsetof(VegetationVertex, normal));
  SetAttribute(2, kVertices, 2, GL_FLOAT, offsetof(VegetationVertex, uv));
  SetAttribute(3, kVertices, 4, GL_UNSIGNED_BYTE,
               offsetof(VegetationVertex, color));
  SetAttribute(4, kVertices, 4, GL_UNSIGNED_BYTE,
               offsetof(VegetationVertex, parameters));
  // The buffer of the instances is bound by every Draw
  SetAttribute(5, kInstances, 4, GL_FLOAT, offsetof(Instance, position_scale));
  SetAttribute(6, kInstances, 4, GL_FLOAT, offsetof(Instance, rotation));
  SetAttribute(7, kInstances, 4, GL_FLOAT, offsetof(Instance, parameters));
  glVertexBindingDivisor(kInstances, 1);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void InstancedMesh::Draw(GLuint instances, std::size_t first,
                         std::size_t count) const {
  glBindVertexArray(vertex_array_);
  glBindVertexBuffer(kInstances, instances,
                     static_cast<GLintptr>(first * sizeof(Instance)),
                     sizeof(Instance));
  glDrawElementsInstanced(GL_TRIANGLES, index_count_, GL_UNSIGNED_INT, nullptr,
                          static_cast<GLsizei>(count));
  glBindVertexArray(0);
}

}  // namespace bibo::world
