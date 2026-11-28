#ifndef BIBO_SCENE_FURRYRENDERER_HPP_
#define BIBO_SCENE_FURRYRENDERER_HPP_
#include <GL/glew.h>

#include <cstddef>
#include <cstdint>
#include <glm/glm.hpp>
#include <memory>
#include <vector>

#include "../Render/ShadowCascades.hpp"
#include "../Resources/Shader.hpp"
#include "BearRenderer.hpp"
#include "FurryModel.hpp"
#include "ViewFrustum.hpp"

namespace bibo {
namespace scene {
/**
 * Draws animals made of rigid parts (FurryModel) like the bear (the shaders of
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
   * @param count Number of animals. They are hidden until they get a pose.
   */
  FurryRenderer(FurryModel model, std::size_t count, const Strands& strands,
                const Bounds& bounds);
  virtual ~FurryRenderer();
  FurryRenderer(const FurryRenderer&) = delete;
  FurryRenderer& operator=(const FurryRenderer&) = delete;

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
   * @return Number of animals drawn by the last DrawShadow
   */
  int GetShadowCount() const { return shadow_count_; }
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
  const FurryModel& GetModel() const { return model_; }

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
   * Moves the vertices [begin, end) of an animal to its pose (in the staging
   * buffer, on one of the threads)
   */
  void MoveVertices(std::size_t index, std::size_t begin, std::size_t end);
  /**
   * The vertices of the animals that are about to be drawn to the graphics
   * card, if their pose changed
   */
  void Upload(const std::vector<std::size_t>& drawn);
  void BindVertices(std::size_t index);

  FurryModel model_;
  std::size_t count_;
  std::size_t vertex_count_;
  Strands strands_;
  Bounds bounds_;
  // bytes of the vertices of one animal in the skin buffer (aligned for the
  // shader storage buffer)
  GLsizeiptr block_size_;
  std::unique_ptr<Shader> skin_shader_;
  std::unique_ptr<Shader> fur_shader_;
  GLuint vertex_array_ = 0, strand_vertex_array_ = 0;
  GLuint skin_buffer_ = 0, color_buffer_ = 0, surface_buffer_ = 0,
         index_buffer_ = 0;
  GLuint spine_buffer_ = 0, fur_buffer_ = 0;
  std::size_t spine_count_ = 0, fur_count_ = 0;
  GLsizei index_count_ = 0;
  // position, normal, bend, comb per vertex, a block per animal
  std::vector<glm::vec4> staging_;
  std::vector<Pose> poses_;
  std::vector<glm::vec3> centers_;
  std::vector<float> radii_;
  int drawn_count_ = 0;
  int shadow_count_ = 0;
  int moved_count_ = 0;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_FURRYRENDERER_HPP_
