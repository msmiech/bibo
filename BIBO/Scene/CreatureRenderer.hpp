#ifndef BIBO_SCENE_CREATURERENDERER_HPP_
#define BIBO_SCENE_CREATURERENDERER_HPP_
#include <GL/glew.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <memory>
#include <vector>

#include "../Render/ShadowCascades.hpp"
#include "../Resources/Shader.hpp"
#include "../World/InstancedMesh.hpp"
#include "../World/Vegetation.hpp"
#include "CreatureMeshes.hpp"

namespace bibo {
namespace scene {
/**
 * Draws the parts of the animals (salmon, splashes) where the game put them in
 * this frame: every model with one instanced draw call, shaded like the
 * vegetation (the shaders of the VegetationRenderer, without wind). Needs an
 * OpenGL context.
 */
class CreatureRenderer {
 public:
  CreatureRenderer();

  /**
   * Removes the parts of the last frame
   */
  void Clear();
  /**
   * @param position Of the origin of the model, rotation: model to world,
   * scale: uniform
   */
  void Add(CreatureModel model, glm::vec3 position, glm::quat rotation,
           float scale);
  /**
   * The body of a sea animal and its tail
   * @param bend How far the tail is bent up at its joint (radians)
   */
  void AddDolphin(glm::vec3 position, glm::quat rotation, float bend,
                  float scale);
  void AddWhale(glm::vec3 position, glm::quat rotation, float bend,
                float scale);
  /**
   * The materials of the world must be bound (World::DrawOpaque)
   */
  void Draw();
  void DrawShadow(const render::ShadowCascade& cascade);
  std::size_t GetPartCount() const;

 private:
  void AddSwimmer(CreatureModel body, CreatureModel tail, float joint,
                  glm::vec3 position, glm::quat rotation, float bend,
                  float scale);
  void Upload();
  void DrawBatches(Shader& program);

  std::unique_ptr<Shader> shader_;
  std::unique_ptr<Shader> depth_shader_;
  std::vector<world::InstancedMesh> meshes_;         // per model
  std::vector<std::vector<world::Instance>> parts_;  // per model
  std::vector<world::Instance> staging_;
  std::vector<std::size_t> firsts_;  // of the models in staging
  render::GlBuffer instance_buffer_;
  bool uploaded_ = false;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_CREATURERENDERER_HPP_
