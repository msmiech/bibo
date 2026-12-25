#ifndef BIBO_WORLD_SKYRENDERER_HPP_
#define BIBO_WORLD_SKYRENDERER_HPP_
#include <GL/glew.h>

#include <memory>

#include "../Render/RenderUtil.hpp"
#include "../Resources/Shader.hpp"

namespace bibo {
namespace world {
/**
 * The sky: a cube map of the sky in all directions (clouds, polar lights), one
 * face is rendered again per frame, so the polar lights and clouds move. Its
 * blurred mip levels light the scene (ambient light, reflections, fog). The
 * background is the cube map and the disk of the sun.
 */
class SkyRenderer {
 public:
  /**
   * @param lowDetail Smaller cube map and fewer samples of the polar lights
   * (software rendering)
   */
  explicit SkyRenderer(bool low_detail);

  /**
   * Renders the next face of the cube map (all of them the first time). Needs
   * the uniforms of the frame (sun, time).
   */
  void Update();
  /**
   * The next update renders all faces (the sky is another one, e.g. the time of
   * the day was changed)
   */
  void Invalidate() { complete_ = false; }
  /**
   * Binds the cube map to its texture unit (render::texture_unit::kEnvironment)
   */
  void Bind() const;
  /**
   * Draws the sky where nothing was drawn yet (at the far plane)
   */
  void Draw();
  GLuint GetEnvironment() const { return environment_; }

 private:
  void RenderFace(int face);
  /**
   * Renders a face into face_ with all of its mip levels and copies them into
   * the cube map (glGenerateMipmap of the cube map would compute all six faces
   * again)
   */
  void UpdateFace(int face);

  std::unique_ptr<Shader> environment_shader_;
  std::unique_ptr<Shader> sky_shader_;
  render::FullscreenTriangle triangle_;
  render::GlTexture environment_;
  render::GlTexture
      face_;  // 2D texture of the size of a face, with its mip levels
  render::GlFramebuffer framebuffer_;
  int size_;
  int levels_;
  int aurora_steps_;
  int next_face_ = 0;
  bool complete_ = false;
};
}  // namespace world
}  // namespace bibo

#endif  // BIBO_WORLD_SKYRENDERER_HPP_
