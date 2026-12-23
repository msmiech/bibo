#ifndef BIBO_RENDER_RENDERER_HPP_
#define BIBO_RENDER_RENDERER_HPP_
#include <GL/glew.h>

#include <glm/glm.hpp>
#include <memory>
#include <vector>

#include "../Resources/Shader.hpp"
#include "FrameUniforms.hpp"
#include "RenderUtil.hpp"
#include "ShadowCascades.hpp"

namespace bibo {
namespace render {
/**
 * Graphics options of a frame (the settings of the game)
 */
struct RenderSettings {
  bool hdr = true;    // tone mapping, color grading and auto exposure
  bool bloom = true;  // and the shafts of sunlight
  bool shadows = true;
  bool normal_mapping = true;
  bool transparency = true;
  bool ground_fog = true;  // the mist low over the ground
  bool wireframe = false;
};

/**
 * The camera the frame is rendered from
 */
struct CameraView {
  glm::mat4 view = glm::mat4(1.0f);
  glm::mat4 projection = glm::mat4(1.0f);
  glm::vec3 position = glm::vec3(0.0f);
  float field_of_view = 60.0f;  // vertical, degrees
  float aspect_ratio = 1.0f;
  float near_plane = 0.1f;
};

/**
 * What the renderer needs from the scene
 */
class RenderableScene {
 public:
  virtual ~RenderableScene() = default;
  virtual CameraView GetCameraView() = 0;
  /**
   * Sun, sky, fog, wind, time (the renderer sets the camera, the shadows and
   * the settings)
   */
  virtual void FillFrameUniforms(FrameUniforms& uniforms) = 0;
  /**
   * Before the scene is drawn, after the frame uniforms are uploaded (e.g. the
   * sky cube map)
   */
  virtual void PrepareFrame() = 0;
  /**
   * Everything that casts a shadow, into the shadow map of the cascade (depth
   * only)
   */
  virtual void DrawShadowCasters(const ShadowCascade& cascade) = 0;
  /**
   * Everything, shaded, into the HDR image (the depth buffer is cleared)
   */
  virtual void DrawMain(const RenderSettings& settings) = 0;
  /**
   * Binds what the ground fog pass reads (Shader/ground_fog.frag: the height
   * of the top of the fog, the field of the stirred up fog, the sky)
   * @return false if the scene has no ground fog
   */
  virtual bool BindGroundFog() { return false; }
};

/**
 * Renders a frame: the cascaded shadow maps of the sun, the scene into an HDR
 * image, the ground fog through its depth (at half the resolution), then the
 * shafts of sunlight, the bloom, the auto exposure (eye adaptation), the color
 * grading and the tone mapping into the window
 */
class Renderer {
 public:
  static constexpr int kCascadeCount = 4;

  Renderer(int width, int height);

  /**
   * Size of the window (framebuffer) in pixels
   */
  void Resize(int width, int height);
  /**
   * Renders the scene into the framebuffer that is bound (the window); the HUD
   * and menus are drawn afterwards
   * @param time_delta For the eye adaptation
   */
  void Render(RenderableScene& scene, const RenderSettings& settings,
              float time_delta);

 private:
  void CreateTargets();
  void RenderShadows(RenderableScene& scene);
  void AdaptExposure(float time_delta);
  void RenderGroundFog();
  /**
   * The bright parts of the exposed image, blurred with every level of the
   * bloom
   */
  void RenderBloom();
  /**
   * The shafts of sunlight between the trees
   * @return How strong they are: they fade out when the sun leaves the image, 0
   * if there are none (nothing is rendered then)
   */
  float RenderSunShafts(const glm::mat4& view_projection, glm::vec3 to_sun);

  int width_, height_;
  int shadow_size_;
  int ground_fog_steps_;
  int sun_shaft_steps_;
  FrameUniformBuffer frame_uniforms_;
  std::vector<ShadowCascade> cascades_;
  FullscreenTriangle triangle_;

  std::unique_ptr<Shader> bright_pass_shader_, bloom_downsample_shader_,
      tent_blur_shader_, luminance_shader_, exposure_shader_, composite_shader_,
      ground_fog_shader_, ground_fog_blur_shader_, ground_fog_composite_shader_,
      sun_shafts_shader_;
  GlTexture shadow_maps_;
  GlFramebuffer shadow_framebuffer_;
  // The depth is a texture, the ground fog reads it
  GlFramebuffer hdr_framebuffer_;
  GlTexture hdr_color_;
  GlTexture hdr_depth_;
  // Only the color of the HDR image (the ground fog is blended into it while
  // it reads the depth)
  GlFramebuffer hdr_color_framebuffer_;
  // The ground fog at half the resolution, and the same blurred along one axis
  GlFramebuffer ground_fog_framebuffers_[2];
  GlTexture ground_fog_textures_[2];
  // The bloom, every level half as large as the one before (the first one is
  // half the size of the image)
  struct BloomLevel {
    GlTexture texture;
    GlFramebuffer framebuffer;
    int width = 1, height = 1;
  };
  std::vector<BloomLevel> bloom_levels_;
  // The shafts of sunlight at half the resolution: dithered, then smoothed
  GlFramebuffer sun_shaft_framebuffers_[2];
  GlTexture sun_shaft_textures_[2];
  GlFramebuffer luminance_framebuffer_;
  GlTexture luminance_texture_;
  GlFramebuffer exposure_framebuffers_[2];
  GlTexture exposure_textures_[2];
  int exposure_index_ = 0;
  bool exposure_reset_ = true;
};
}  // namespace render
}  // namespace bibo

#endif  // BIBO_RENDER_RENDERER_HPP_
