#ifndef BIBO_SCENE_BEARRENDERER_HPP_
#define BIBO_SCENE_BEARRENDERER_HPP_
#include <GL/glew.h>

#include <cstddef>
#include <glm/glm.hpp>
#include <vector>

#include "../Resources/Shader.hpp"
#include "../Resources/SkinnedModel.hpp"
#include "FurDrawing.hpp"

namespace bibo {
namespace scene {
/**
 * Draws the bear: the skinned mesh (skin, eyes, nose) and the fur strands. The
 * vertices are skinned on the CPU (BearCharacter) and uploaded once per frame;
 * the strands are generated on the GPU from them (bear_fur.vert), so there is
 * no geometry per strand in memory, only where it grows (Fur.hpp,
 * GenerateStrands). Far away fewer, wider strands are drawn (level of detail).
 */
class BearRenderer {
 public:
  /**
   * @param shaders Shared by the renderers of fur, must outlive them
   */
  BearRenderer(const FurShaders& shaders, const resources::SkinnedModel& model,
               std::size_t strand_count);

  /**
   * @param fur_offsets Bend of the guide hairs (fur::GuideHairs)
   */
  void Upload(const std::vector<glm::vec3>& positions,
              const std::vector<glm::vec3>& normals,
              const std::vector<glm::vec3>& fur_offsets,
              const std::vector<glm::vec3>& comb_directions);
  /**
   * Only the surface (e.g. into the shadow map), the shader needs a "position"
   * attribute at location 0
   */
  void DrawSurface(Shader* shader);
  /**
   * Skin, eyes and fur with lighting and shadows
   * @param center Center of the bear (for the level of detail)
   */
  void DrawShaded(const BearRenderContext& context, glm::vec3 center);
  /**
   * Length of the longest fur (world units), e.g. longer for a bigger bear
   * (default: fur::kMaxLength)
   */
  void SetMaxFurLength(float length) { max_fur_length_ = length; }

 private:
  const FurShaders& shaders_;
  SkinSurface surface_;
  StrandBuffer strands_;
  std::vector<SkinVertex> vertices_;
  render::GlBuffer vertex_buffer_;
  float max_fur_length_ = fur::kMaxLength;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_BEARRENDERER_HPP_
