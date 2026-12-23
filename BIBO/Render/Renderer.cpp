#include "Renderer.hpp"

#include <algorithm>
#include <iostream>
#include <utility>

namespace bibo::render {

namespace {
// View depth where the shadow cascades end
const std::vector<float> kCascadeSplits = {14.0f, 42.0f, 120.0f, 320.0f};
// Objects this far between the sun and a cascade still cast shadows into it
const float kCasterDistance = 220.0f;
const int kLuminanceSize = 128;
const float kBloomThreshold = 1.0f;  // after the exposure
const float kBloomStrength = 1.1f;
const int kBloomLevels = 6;
// How much of a level is replaced by the wider glow of the smaller ones
const float kBloomScatter = 0.62f;
const float kSunShaftStrength = 0.24f;
// The shafts fade out until the sun is this far outside of the image (in parts
// of it)
const float kSunShaftMargin = 0.9f;
// Average luminance that is shown as middle gray, and the range of the exposure
// (a bright day stays bright)
const float kExposureKey = 0.16f;
const float kMinExposure = 0.35f, kMaxExposure = 1.6f;
// Between these exposures the eyes get used to the dark: the colors turn cool
const glm::vec2 kDimExposure(1.0f, 1.6f);

GlTexture CreateTexture(GLenum internal_format, int width, int height,
                        int levels, GLenum filter) {
  GlTexture texture;
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexStorage2D(GL_TEXTURE_2D, levels, internal_format, width, height);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                  filter == GL_LINEAR_MIPMAP_LINEAR ? GL_LINEAR : filter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);
  return texture;
}

GlFramebuffer CreateFramebuffer(GLuint color_texture) {
  GlFramebuffer framebuffer;
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                         color_texture, 0);
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
    std::cerr << "ERROR: Framebuffer not complete!" << std::endl;
  }
  return framebuffer;
}

std::unique_ptr<Shader> FullscreenShader(const std::string& fragment_shader) {
  return std::make_unique<Shader>("Shader/fullscreen.vert",
                                  "Shader/" + fragment_shader);
}

void BindTexture(int unit, GLuint texture) {
  glActiveTexture(GL_TEXTURE0 + unit);
  glBindTexture(GL_TEXTURE_2D, texture);
}

/**
 * Saves the blend function and restores it when it goes out of scope
 */
class BlendFunctionGuard {
 public:
  BlendFunctionGuard() {
    glGetIntegerv(GL_BLEND_SRC_RGB, &source_color_);
    glGetIntegerv(GL_BLEND_DST_RGB, &destination_color_);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &source_alpha_);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &destination_alpha_);
  }
  ~BlendFunctionGuard() {
    glBlendFuncSeparate(static_cast<GLenum>(source_color_),
                        static_cast<GLenum>(destination_color_),
                        static_cast<GLenum>(source_alpha_),
                        static_cast<GLenum>(destination_alpha_));
  }
  BlendFunctionGuard(const BlendFunctionGuard&) = delete;
  BlendFunctionGuard& operator=(const BlendFunctionGuard&) = delete;

 private:
  GLint source_color_ = 0, destination_color_ = 0, source_alpha_ = 0,
        destination_alpha_ = 0;
};
}  // namespace

Renderer::Renderer(int width, int height)
    : width_(std::max(width, 1)),
      height_(std::max(height, 1)),
      shadow_size_(IsSoftwareRenderer() ? 1024 : 2048),
      ground_fog_steps_(IsSoftwareRenderer() ? 6 : 16),
      sun_shaft_steps_(IsSoftwareRenderer() ? 8 : 24),
      bright_pass_shader_(FullscreenShader("bright_pass.frag")),
      bloom_downsample_shader_(FullscreenShader("bloom_downsample.frag")),
      tent_blur_shader_(FullscreenShader("tent_blur.frag")),
      luminance_shader_(FullscreenShader("luminance.frag")),
      exposure_shader_(FullscreenShader("exposure.frag")),
      composite_shader_(FullscreenShader("post_processing_shader.frag")),
      ground_fog_shader_(FullscreenShader("ground_fog.frag")),
      ground_fog_blur_shader_(FullscreenShader("ground_fog_blur.frag")),
      ground_fog_composite_shader_(
          FullscreenShader("ground_fog_composite.frag")),
      sun_shafts_shader_(FullscreenShader("sun_shafts.frag")) {
  // Shadow maps: one layer per cascade, compared with the depth by the hardware
  // (sampler2DArrayShadow)
  glBindTexture(GL_TEXTURE_2D_ARRAY, shadow_maps_);
  glTexStorage3D(GL_TEXTURE_2D_ARRAY, 1, GL_DEPTH_COMPONENT24, shadow_size_,
                 shadow_size_, kCascadeCount);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE,
                  GL_COMPARE_REF_TO_TEXTURE);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
  glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, shadow_framebuffer_);
  glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, shadow_maps_,
                            0, 0);
  glDrawBuffer(GL_NONE);
  glReadBuffer(GL_NONE);
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
    std::cerr << "ERROR: Shadow framebuffer not complete!" << std::endl;
  }

  // Eye adaptation: two 1 x 1 textures, the previous exposure and the new one
  for (int i = 0; i < 2; ++i) {
    exposure_textures_[i] = CreateTexture(GL_R32F, 1, 1, 1, GL_NEAREST);
    exposure_framebuffers_[i] = CreateFramebuffer(exposure_textures_[i]);
    // glClearBufferfv reads four components, also for a texture with one
    const float one[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    glClearBufferfv(GL_COLOR, 0, one);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  CreateTargets();
}

void Renderer::CreateTargets() {
  // HDR image of the scene
  hdr_color_ = CreateTexture(GL_RGBA16F, width_, height_, 1, GL_LINEAR);
  hdr_depth_ =
      CreateTexture(GL_DEPTH_COMPONENT24, width_, height_, 1, GL_NEAREST);
  hdr_framebuffer_ = CreateFramebuffer(hdr_color_);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D,
                         hdr_depth_, 0);
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
    std::cerr << "ERROR: Framebuffer not complete!" << std::endl;
  }
  hdr_color_framebuffer_ = CreateFramebuffer(hdr_color_);
  // Ground fog at half the resolution: scattered light and transmittance
  for (int i = 0; i < 2; ++i) {
    ground_fog_textures_[i] =
        CreateTexture(GL_RGBA16F, std::max(width_ / 2, 1),
                      std::max(height_ / 2, 1), 1, GL_NEAREST);
    ground_fog_framebuffers_[i] = CreateFramebuffer(ground_fog_textures_[i]);
  }
  // Shafts of sunlight at half the resolution
  for (int i = 0; i < 2; ++i) {
    sun_shaft_textures_[i] =
        CreateTexture(GL_RGBA16F, std::max(width_ / 2, 1),
                      std::max(height_ / 2, 1), 1, GL_LINEAR);
    sun_shaft_framebuffers_[i] = CreateFramebuffer(sun_shaft_textures_[i]);
  }
  // Bloom from half the resolution down
  bloom_levels_.clear();
  for (int i = 0; i < kBloomLevels; ++i) {
    BloomLevel level;
    level.width = std::max(width_ >> (i + 1), 1);
    level.height = std::max(height_ >> (i + 1), 1);
    level.texture =
        CreateTexture(GL_RGBA16F, level.width, level.height, 1, GL_LINEAR);
    level.framebuffer = CreateFramebuffer(level.texture);
    bloom_levels_.push_back(std::move(level));
  }
  // Luminance with all mip levels down to 1 x 1
  int levels = 1;
  while ((kLuminanceSize >> levels) > 0) {
    ++levels;
  }
  luminance_texture_ = CreateTexture(GL_R16F, kLuminanceSize, kLuminanceSize,
                                     levels, GL_LINEAR_MIPMAP_LINEAR);
  luminance_framebuffer_ = CreateFramebuffer(luminance_texture_);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::Resize(int new_width, int new_height) {
  if (new_width <= 0 || new_height <= 0 ||
      (new_width == width_ && new_height == height_)) {
    return;
  }
  width_ = new_width;
  height_ = new_height;
  CreateTargets();
}

void Renderer::RenderShadows(RenderableScene& scene) {
  glBindFramebuffer(GL_FRAMEBUFFER, shadow_framebuffer_);
  glViewport(0, 0, shadow_size_, shadow_size_);
  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glDisable(GL_CULL_FACE);
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(1.1f, 2.0f);
  for (int i = 0; i < static_cast<int>(cascades_.size()); ++i) {
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, shadow_maps_,
                              0, i);
    glClear(GL_DEPTH_BUFFER_BIT);
    scene.DrawShadowCasters(cascades_[i]);
  }
  glDisable(GL_POLYGON_OFFSET_FILL);
}

void Renderer::Render(RenderableScene& scene, const RenderSettings& settings,
                      float time_delta) {
  GLint output_framebuffer;
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &output_framebuffer);
  GLint polygon_mode[2];
  glGetIntegerv(GL_POLYGON_MODE, polygon_mode);
  glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

  // 1. Uniforms of the frame
  CameraView camera = scene.GetCameraView();
  glm::vec3 to_sun(0.0f, 1.0f, 0.0f);
  FrameUniforms uniforms;
  scene.FillFrameUniforms(uniforms);
  to_sun = glm::vec3(uniforms.sun_direction_shadows);
  cascades_ = ComputeCascades(
      camera.view, camera.field_of_view, camera.aspect_ratio, camera.near_plane,
      kCascadeSplits, to_sun, shadow_size_, kCasterDistance);
  uniforms.view = camera.view;
  uniforms.projection = camera.projection;
  uniforms.view_projection = camera.projection * camera.view;
  uniforms.inverse_view_projection = glm::inverse(uniforms.view_projection);
  for (int i = 0; i < kCascadeCount; ++i) {
    uniforms.light_space[i] = cascades_[i].light_space;
    uniforms.cascade_splits[i] = cascades_[i].split_far;
    uniforms.cascade_texel_sizes[i] = cascades_[i].texel_size;
  }
  uniforms.camera_position_time =
      glm::vec4(camera.position, uniforms.camera_position_time.w);
  uniforms.sun_direction_shadows.w = settings.shadows ? 1.0f : 0.0f;
  uniforms.sun_color_normal_mapping.w = settings.normal_mapping ? 1.0f : 0.0f;
  uniforms.viewport = glm::vec4(width_, height_, 1.0f / width_, 1.0f / height_);
  uniforms.shadow_settings.x = static_cast<float>(kCascadeCount);
  frame_uniforms_.Upload(uniforms);
  frame_uniforms_.Bind();
  scene.PrepareFrame();

  // 2. Shadow maps
  if (settings.shadows) {
    glPolygonMode(GL_FRONT_AND_BACK, static_cast<GLenum>(polygon_mode[0]));
    RenderShadows(scene);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
  }

  // 3. The scene into the HDR image
  glBindFramebuffer(GL_FRAMEBUFFER, hdr_framebuffer_);
  glViewport(0, 0, width_, height_);
  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glActiveTexture(GL_TEXTURE0 + texture_unit::kShadowMaps);
  glBindTexture(GL_TEXTURE_2D_ARRAY, shadow_maps_);
  glActiveTexture(GL_TEXTURE0);
  glPolygonMode(GL_FRONT_AND_BACK, static_cast<GLenum>(polygon_mode[0]));
  scene.DrawMain(settings);
  glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

  // 4. The ground fog through the depth of the scene
  if (settings.ground_fog && !settings.wireframe && scene.BindGroundFog()) {
    RenderGroundFog();
  }

  // 5. Exposure, bloom, shafts of sunlight, then the color grading and the tone
  // mapping into the output
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  const bool light_effects =
      settings.hdr && settings.bloom && !settings.wireframe;
  float shafts = 0.0f;
  if (settings.hdr) {
    AdaptExposure(time_delta);
  }
  if (light_effects) {
    RenderBloom();
    shafts = RenderSunShafts(uniforms.view_projection, to_sun);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(output_framebuffer));
  glViewport(0, 0, width_, height_);
  composite_shader_->Enable();
  BindTexture(0, hdr_color_);
  BindTexture(1, bloom_levels_[0].texture);
  BindTexture(2, exposure_textures_[exposure_index_]);
  BindTexture(3, sun_shaft_textures_[1]);
  composite_shader_->Set("hdrEnabled", settings.hdr);
  composite_shader_->Set("bloomEnabled", light_effects);
  composite_shader_->Set("bloomStrength", kBloomStrength);
  composite_shader_->Set("shaftsStrength", shafts * kSunShaftStrength);
  composite_shader_->Set("dimExposure", kDimExposure);
  triangle_.Draw();
  for (int unit = 3; unit >= 0; --unit) {
    BindTexture(unit, 0);
  }
  glActiveTexture(GL_TEXTURE0 + texture_unit::kShadowMaps);
  glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
  glActiveTexture(GL_TEXTURE0);
  glEnable(GL_DEPTH_TEST);
  glPolygonMode(GL_FRONT_AND_BACK, static_cast<GLenum>(polygon_mode[0]));
}

void Renderer::RenderGroundFog() {
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_BLEND);
  glActiveTexture(GL_TEXTURE0 + texture_unit::kSceneDepth);
  glBindTexture(GL_TEXTURE_2D, hdr_depth_);
  // Marched at half the resolution, then blurred (across, then down)
  glBindFramebuffer(GL_FRAMEBUFFER, ground_fog_framebuffers_[0]);
  glViewport(0, 0, std::max(width_ / 2, 1), std::max(height_ / 2, 1));
  ground_fog_shader_->Enable();
  ground_fog_shader_->Set("steps", ground_fog_steps_);
  triangle_.Draw();
  ground_fog_blur_shader_->Enable();
  GLint direction = ground_fog_blur_shader_->GetUniformLocation("direction");
  for (int pass = 0; pass < 2; ++pass) {
    glBindFramebuffer(GL_FRAMEBUFFER, ground_fog_framebuffers_[1 - pass]);
    BindTexture(0, ground_fog_textures_[pass]);
    glUniform2i(direction, pass == 0 ? 1 : 0, pass == 0 ? 0 : 1);
    triangle_.Draw();
  }
  // Blended over the color of the scene: color * transmittance + scattered
  // light
  glBindFramebuffer(GL_FRAMEBUFFER, hdr_color_framebuffer_);
  glViewport(0, 0, width_, height_);
  BlendFunctionGuard blend_function;
  glEnable(GL_BLEND);
  glBlendFuncSeparate(GL_ONE, GL_SRC_ALPHA, GL_ZERO, GL_ONE);
  ground_fog_composite_shader_->Enable();
  BindTexture(0, ground_fog_textures_[0]);
  triangle_.Draw();
  glDisable(GL_BLEND);
  BindTexture(0, 0);
  BindTexture(texture_unit::kSceneDepth, 0);
  glActiveTexture(GL_TEXTURE0);
}

void Renderer::AdaptExposure(float time_delta) {
  // Average luminance and the exposure adapted to it
  glBindFramebuffer(GL_FRAMEBUFFER, luminance_framebuffer_);
  glViewport(0, 0, kLuminanceSize, kLuminanceSize);
  luminance_shader_->Enable();
  BindTexture(0, hdr_color_);
  triangle_.Draw();
  glBindTexture(GL_TEXTURE_2D, luminance_texture_);
  glGenerateMipmap(GL_TEXTURE_2D);
  int previous = exposure_index_;
  exposure_index_ = 1 - exposure_index_;
  glBindFramebuffer(GL_FRAMEBUFFER, exposure_framebuffers_[exposure_index_]);
  glViewport(0, 0, 1, 1);
  exposure_shader_->Enable();
  BindTexture(0, luminance_texture_);
  BindTexture(1, exposure_textures_[previous]);
  exposure_shader_->Set("timeDelta", time_delta);
  exposure_shader_->Set("reset", exposure_reset_);
  exposure_shader_->Set("key", kExposureKey);
  exposure_shader_->Set("exposureRange", glm::vec2(kMinExposure, kMaxExposure));
  triangle_.Draw();
  exposure_reset_ = false;
  BindTexture(1, 0);
  BindTexture(0, 0);
}

void Renderer::RenderBloom() {
  // Bright parts at half the resolution
  const BloomLevel& first = bloom_levels_.front();
  glBindFramebuffer(GL_FRAMEBUFFER, first.framebuffer);
  glViewport(0, 0, first.width, first.height);
  bright_pass_shader_->Enable();
  BindTexture(0, hdr_color_);
  BindTexture(2, exposure_textures_[exposure_index_]);
  bright_pass_shader_->Set("threshold", kBloomThreshold);
  triangle_.Draw();
  BindTexture(2, 0);
  // Every level from the one above it ...
  bloom_downsample_shader_->Enable();
  for (std::size_t i = 1; i < bloom_levels_.size(); ++i) {
    glBindFramebuffer(GL_FRAMEBUFFER, bloom_levels_[i].framebuffer);
    glViewport(0, 0, bloom_levels_[i].width, bloom_levels_[i].height);
    BindTexture(0, bloom_levels_[i - 1].texture);
    triangle_.Draw();
  }
  // ... and back up: a sharp core with a glow that gets wider and fainter
  BlendFunctionGuard blend_function;
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  tent_blur_shader_->Enable();
  tent_blur_shader_->Set("opacity", kBloomScatter);
  for (std::size_t i = bloom_levels_.size() - 1; i > 0; --i) {
    glBindFramebuffer(GL_FRAMEBUFFER, bloom_levels_[i - 1].framebuffer);
    glViewport(0, 0, bloom_levels_[i - 1].width, bloom_levels_[i - 1].height);
    BindTexture(0, bloom_levels_[i].texture);
    triangle_.Draw();
  }
  glDisable(GL_BLEND);
  BindTexture(0, 0);
}

float Renderer::RenderSunShafts(const glm::mat4& view_projection,
                                glm::vec3 to_sun) {
  const glm::vec4 clip = view_projection * glm::vec4(to_sun, 0.0f);
  if (clip.w <= 1e-3f) {
    return 0.0f;  // behind the camera
  }
  const glm::vec2 sun = glm::vec2(clip) / clip.w * 0.5f + 0.5f;
  const float outside =
      glm::length(sun - glm::clamp(sun, glm::vec2(0.0f), glm::vec2(1.0f)));
  const float strength = 1.0f - glm::smoothstep(0.0f, kSunShaftMargin, outside);
  if (strength <= 0.0f) {
    return 0.0f;
  }
  glViewport(0, 0, std::max(width_ / 2, 1), std::max(height_ / 2, 1));
  glBindFramebuffer(GL_FRAMEBUFFER, sun_shaft_framebuffers_[0]);
  sun_shafts_shader_->Enable();
  BindTexture(texture_unit::kSceneDepth, hdr_depth_);
  sun_shafts_shader_->Set("sunPosition", sun);
  sun_shafts_shader_->Set("steps", sun_shaft_steps_);
  triangle_.Draw();
  BindTexture(texture_unit::kSceneDepth, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, sun_shaft_framebuffers_[1]);
  tent_blur_shader_->Enable();
  tent_blur_shader_->Set("opacity", 1.0f);
  BindTexture(0, sun_shaft_textures_[0]);
  triangle_.Draw();
  BindTexture(0, 0);
  return strength;
}

}  // namespace bibo::render
