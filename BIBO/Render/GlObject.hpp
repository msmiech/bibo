#ifndef BIBO_RENDER_GLOBJECT_HPP_
#define BIBO_RENDER_GLOBJECT_HPP_
#include <GL/glew.h>

#include <utility>

namespace bibo {
namespace render {
/**
 * Owns an OpenGL object: creates it, deletes it and can be used like its name
 * (e.g. glBindBuffer(GL_ARRAY_BUFFER, buffer)). It can be moved, but not
 * copied, so classes that only own such objects need no destructor. The OpenGL
 * context must be current when it is created and deleted.
 */
template <typename Kind>
class GlObject {
 public:
  GlObject() { Kind::Create(&name_); }
  ~GlObject() {
    if (name_ != 0) {
      Kind::Delete(&name_);
    }
  }
  GlObject(GlObject&& other) noexcept : name_(std::exchange(other.name_, 0)) {}
  GlObject& operator=(GlObject&& other) noexcept {
    std::swap(name_, other.name_);
    return *this;
  }
  GlObject(const GlObject&) = delete;
  GlObject& operator=(const GlObject&) = delete;

  operator GLuint() const { return name_; }

 private:
  GLuint name_ = 0;
};

struct BufferKind {
  static void Create(GLuint* name) { glGenBuffers(1, name); }
  static void Delete(const GLuint* name) { glDeleteBuffers(1, name); }
};
struct VertexArrayKind {
  static void Create(GLuint* name) { glGenVertexArrays(1, name); }
  static void Delete(const GLuint* name) { glDeleteVertexArrays(1, name); }
};
struct TextureKind {
  static void Create(GLuint* name) { glGenTextures(1, name); }
  static void Delete(const GLuint* name) { glDeleteTextures(1, name); }
};
struct FramebufferKind {
  static void Create(GLuint* name) { glGenFramebuffers(1, name); }
  static void Delete(const GLuint* name) { glDeleteFramebuffers(1, name); }
};

using GlBuffer = GlObject<BufferKind>;
using GlVertexArray = GlObject<VertexArrayKind>;
using GlTexture = GlObject<TextureKind>;
using GlFramebuffer = GlObject<FramebufferKind>;
}  // namespace render
}  // namespace bibo

#endif  // BIBO_RENDER_GLOBJECT_HPP_
