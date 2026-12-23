#ifndef BIBO_SCENE_FURDRAWING_HPP_
#define BIBO_SCENE_FURDRAWING_HPP_
#include <GL/glew.h>

#include <cstddef>
#include <glm/glm.hpp>
#include <vector>

#include "../Render/GlObject.hpp"
#include "../Render/RenderUtil.hpp"
#include "../Resources/Shader.hpp"
#include "Fur.hpp"

namespace bibo {
namespace scene {
/**
 * What the bears and the animals with fur need to be drawn like the rest of the
 * scene (the sun, sky and shadows come from the frame uniforms)
 */
struct BearRenderContext {
  glm::mat4 view = glm::mat4(1.0f);
  glm::mat4 projection = glm::mat4(1.0f);
  glm::vec3 eye = glm::vec3(0.0f);
};

/**
 * A vertex of a skin that was moved to its pose on the CPU. The strands are
 * generated on the GPU from the same vertices (bear_fur.vert).
 */
struct SkinVertex {
  glm::vec4 position, normal;
  glm::vec4 bend;  // of the fur (fur::GuideHairs) or the spines
  glm::vec4 comb;  // direction of the fur
};

/**
 * What stays the same of a skin while it moves: the colors, the surfaces
 * (SkinnedModel::Surface) and the triangles. The moved vertices are in a buffer
 * of the renderer.
 */
class SkinSurface {
 public:
  SkinSurface(const std::vector<glm::vec4>& colors,
              const std::vector<float>& surfaces,
              const std::vector<unsigned int>& indices);

  /**
   * @param vertices Buffer of SkinVertex
   * @param offset Of the first vertex in the buffer (bytes)
   */
  void Draw(GLuint vertices, GLintptr offset = 0) const;
  GLuint GetColorBuffer() const { return color_buffer_; }

 private:
  render::GlVertexArray vertex_array_;
  render::GlBuffer color_buffer_, surface_buffer_, index_buffer_;
  GLsizei index_count_;
};

/**
 * Where the strands of a fur grow (fur::GenerateStrands), in the graphics
 * memory. They are in random order, so the first ones are spread over the whole
 * skin.
 */
class StrandBuffer {
 public:
  explicit StrandBuffer(const std::vector<fur::Strand>& strands);

  bool IsEmpty() const { return count_ == 0; }
  std::size_t GetCount() const { return count_; }
  GLuint GetBuffer() const { return buffer_; }

 private:
  render::GlBuffer buffer_;
  std::size_t count_;
};

/**
 * The shaders of the bears and of the animals with fur
 */
class FurShaders {
 public:
  FurShaders();
  /**
   * The next surfaces are drawn as skin, eyes and noses with lighting and
   * shadows
   */
  void EnableSkin(const BearRenderContext& context) const;
  /**
   * How much of the strands is drawn at a distance: all of them (1) up to
   * full_detail_distance, then fewer (and wider) ones
   */
  static float StrandDetail(float distance, float full_detail_distance);

 private:
  friend class StrandPass;
  Shader skin_, fur_;
  render::GlVertexArray vertex_array_;  // the strands have no attributes
};

/**
 * Draws strands from when it is created until it goes out of scope (then the
 * OpenGL state is restored)
 */
class StrandPass {
 public:
  static constexpr int kSegments = 4;  // of a strand

  StrandPass(const FurShaders& shaders, const BearRenderContext& context);
  ~StrandPass();
  StrandPass(const StrandPass&) = delete;
  StrandPass& operator=(const StrandPass&) = delete;

  /**
   * The skin on which the next strands grow
   * @param vertices Buffer of SkinVertex, the skin begins at offset (bytes) and
   * has vertex_count vertices
   */
  void SetSkin(const SkinSurface& surface, GLuint vertices, GLintptr offset,
               std::size_t vertex_count);
  /**
   * @param detail See FurShaders::StrandDetail
   * @param length Of the longest strands, width: at their root (world units)
   * @param spines They are stiff and banded
   */
  void Draw(const StrandBuffer& strands, float detail, float length,
            float width, bool spines = false);

 private:
  const Shader& shader_;
  render::ScopedCapability blend_, cull_face_;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_FURDRAWING_HPP_
