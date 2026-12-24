#ifndef BIBO_SCENE_FURRYRENDERER_HPP_
#define BIBO_SCENE_FURRYRENDERER_HPP_
#include <GL/glew.h>

#include <cstddef>
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

#include "../Render/ShadowCascades.hpp"
#include "../Resources/Shader.hpp"
#include "FurDrawing.hpp"
#include "FurryModel.hpp"
#include "ViewFrustum.hpp"

namespace bibo {
namespace scene {
/**
 * Draws animals made of moving parts (FurryModel) like the bear (the shaders of
 * the BearRenderer): the skin with the eyes and the nose, the fur and the
 * spines (stiff, banded strands). The vertices of an animal are moved on the
 * CPU (as SetPose placed it last) and uploaded, the strands are generated on
 * the GPU.
 *
 * An animal only costs what is seen of it: its vertices are moved and uploaded
 * when it is drawn and its pose changed since they were moved last, so an
 * animal behind the camera or one that stands still costs nothing. Far away
 * fewer, wider strands are drawn, further away only the skin, and beyond
 * kDrawDistance nothing; only the animals close to the camera cast shadows.
 * Needs an OpenGL context.
 */
class FurryRenderer {
 public:
  struct Strands {
    std::size_t fur_count = 0;
    std::size_t spine_count = 0;
    // of the longest spines (world units), the fur is as long as the fur of the
    // bear
    float spine_length = 0.0f;
    float spine_width = 0.0f;
    std::uint32_t fur_seed = 1;
    std::uint32_t spine_seed = 2;
  };
  /**
   * Sphere around an animal in the space of its first part (for view frustum
   * culling and the level of detail)
   */
  struct Bounds {
    glm::vec3 center = glm::vec3(0.0f);
    float radius = 1.0f;
  };

  // Animals further from the camera than this cast no shadow (it would be
  // smaller than a few texels of the shadow map), are drawn without strands
  // (only the skin, which has the colors of the fur), are not drawn at all
  static constexpr float kShadowDistance = 120.0f, kFurDistance = 150.0f,
                         kDrawDistance = 300.0f;
  // The shadow of an animal lies within this many times its radius of it (the
  // sun of the island is low)
  static constexpr float kShadowReach = 4.0f;

  /**
   * @param shaders Shared by the renderers of fur, must outlive them
   * @param count Number of animals. They are hidden until they get a pose.
   */
  FurryRenderer(const FurShaders& shaders, FurryModel model, std::size_t count,
                const Strands& strands, const Bounds& bounds);

  /**
   * Where an animal is in this frame
   * @param parts Model matrix of every part (with the scale), indexed by
   * FurryModel::parts
   * @param bristle 0 to 1: the spines stand up
   */
  void SetPose(std::size_t index, const std::vector<glm::mat4>& parts,
               float bristle = 0.0f);
  /**
   * The animal is not there (e.g. a raccoon in the woods): it is not drawn
   * until it gets a pose again
   */
  void SetHidden(std::size_t index);
  /**
   * Only the surfaces into a shadow map: the animals whose shadow can be seen
   * in it. That is an animal close enough to the camera, whose shadow (which
   * lies on the ground next to it) can be in the view of the camera and in the
   * slice of the view that the map is for. The shader needs a "position"
   * attribute at location 0.
   * @param frustum What the camera sees, eye: its position
   */
  void DrawShadow(Shader* shader, const render::ShadowCascade& cascade,
                  const ViewFrustum& frustum, glm::vec3 eye);
  /**
   * Skin, eyes, fur and spines with lighting and shadows (the animals outside
   * of the frustum and the ones too far away are left out)
   */
  void DrawShaded(const BearRenderContext& context, const ViewFrustum& frustum);
  /**
   * @return Number of animals drawn by the last DrawShaded
   */
  int GetDrawnCount() const { return drawn_count_; }
  std::size_t GetCount() const { return count_; }
  /**
   * @return How many times the vertices of an animal were moved (and uploaded)
   * since the last call
   */
  int TakeMovedCount();

 private:
  // The pose an animal was given and whether its vertices have been moved there
  // (and uploaded) yet
  struct Pose {
    std::vector<glm::mat4> parts;
    float bristle = 0.0f;
    bool hidden = true;
    bool stale = false;
  };

  /**
   * Moves the vertices [begin, end) of an animal to its pose (on one of
   * the threads)
   */
  void MoveVertices(std::size_t index, std::size_t begin, std::size_t end);
  /**
   * The vertices of the animals that are about to be drawn to the graphics
   * card, if their pose changed
   */
  void Upload(const std::vector<std::size_t>& drawn);
  // Where the vertices of an animal are in vertex_buffer_ (bytes)
  GLintptr OffsetOf(std::size_t index) const {
    return static_cast<GLintptr>(index * block_size_ * sizeof(SkinVertex));
  }

  const FurShaders& shaders_;
  FurryModel model_;
  std::size_t count_;
  std::size_t vertex_count_;  // of an animal
  Strands strands_;
  Bounds bounds_;
  SkinSurface surface_;
  StrandBuffer fur_buffer_, spine_buffer_;
  // The vertices of all animals. Each one has a block of this many vertices (a
  // bit more than it needs, aligned for a shader storage buffer).
  std::size_t block_size_;
  std::vector<SkinVertex> vertices_;
  render::GlBuffer vertex_buffer_;
  std::vector<Pose> poses_;
  std::vector<glm::vec3> centers_;
  std::vector<float> radii_;
  int drawn_count_ = 0;
  int moved_count_ = 0;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_FURRYRENDERER_HPP_
