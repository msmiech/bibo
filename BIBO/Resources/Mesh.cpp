#include "Mesh.hpp"

namespace bibo::resources {

namespace {
std::vector<glm::vec3> ToGlm(const aiVector3D* values, unsigned int count) {
  std::vector<glm::vec3> result;
  for (unsigned int i = 0; values && i < count; ++i) {
    result.emplace_back(values[i].x, values[i].y, values[i].z);
  }
  return result;
}

/**
 * The values of an attribute (one per vertex) for the current vertex array
 */
template <typename Vector>
void UploadAttribute(GLuint buffer, GLint location,
                     const std::vector<Vector>& values) {
  if (values.empty() || location < 0) {
    return;
  }
  glBindBuffer(GL_ARRAY_BUFFER, buffer);
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(values.size() * sizeof(Vector)),
               values.data(), GL_STATIC_DRAW);
  glVertexAttribPointer(static_cast<GLuint>(location), Vector::length(),
                        GL_FLOAT, GL_FALSE, 0, nullptr);
  glEnableVertexAttribArray(static_cast<GLuint>(location));
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}
}  // namespace

Mesh::Mesh(const Shader& shader, const aiMesh& mesh, const Material& material,
           Texture* texture)
    : vertices(ToGlm(mesh.mVertices, mesh.mNumVertices)),
      normals(ToGlm(mesh.mNormals, mesh.mNumVertices)),
      tangents(ToGlm(mesh.mTangents, mesh.mNumVertices)),
      bitangents(ToGlm(mesh.mBitangents, mesh.mNumVertices)),
      material_(material),
      texture_(texture) {
  for (const glm::vec3& uv : ToGlm(mesh.mTextureCoords[0], mesh.mNumVertices)) {
    tex_coords.emplace_back(uv.x, uv.y);
  }
  for (unsigned int i = 0; i < mesh.mNumFaces; ++i) {
    // The files are loaded with aiProcess_Triangulate, only points and lines
    // are left besides the triangles
    const aiFace& face = mesh.mFaces[i];
    if (face.mNumIndices == 3) {
      indices.insert(indices.end(), face.mIndices, face.mIndices + 3);
    }
  }

  glBindVertexArray(vertex_array_);
  UploadAttribute(attribute_buffers_[0], shader.GetAttribLocation("position"),
                  vertices);
  UploadAttribute(attribute_buffers_[1], shader.GetAttribLocation("normal"),
                  normals);
  UploadAttribute(attribute_buffers_[2], shader.GetAttribLocation("uv"),
                  tex_coords);
  UploadAttribute(attribute_buffers_[3], shader.GetAttribLocation("tangentIN"),
                  tangents);
  UploadAttribute(attribute_buffers_[4],
                  shader.GetAttribLocation("bitangentIN"), bitangents);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(indices.size() * sizeof(GLuint)),
               indices.data(), GL_STATIC_DRAW);
  glBindVertexArray(0);
}

void Mesh::Draw(const Shader& shader) const {
  shader.Set("material.diffuse", material_.diffuse);
  shader.Set("material.shininess", material_.shininess);
  if (texture_) {
    texture_->Bind();
  }
  glBindVertexArray(vertex_array_);
  glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()),
                 GL_UNSIGNED_INT, nullptr);
  glBindVertexArray(0);
  if (texture_) {
    texture_->Unbind();
  }
}

}  // namespace bibo::resources
