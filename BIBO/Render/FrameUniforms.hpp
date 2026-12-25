#ifndef BIBO_RENDER_FRAMEUNIFORMS_HPP_
#define BIBO_RENDER_FRAMEUNIFORMS_HPP_
#include <GL/glew.h>

#include <glm/glm.hpp>

#include "GlObject.hpp"

namespace bibo {
namespace render {
constexpr int kMaxShadowCascades = 4;
// Animals (and where they just were) that push the plants aside
// (world::FoliageInteraction)
constexpr int kMaxFoliageInteractors = 16;

/**
 * The data of a frame that all shaders of the scene use (uniform buffer, layout
 * std140, see Shader/include/frame.glsl)
 */
struct FrameUniforms {
  glm::mat4 view = glm::mat4(1.0f);
  glm::mat4 projection = glm::mat4(1.0f);
  glm::mat4 view_projection = glm::mat4(1.0f);
  glm::mat4 inverse_view_projection = glm::mat4(1.0f);
  glm::mat4 light_space[kMaxShadowCascades];
  glm::vec4 cascade_splits = glm::vec4(0.0f);
  glm::vec4 cascade_texel_sizes = glm::vec4(0.0f);
  glm::vec4 camera_position_time = glm::vec4(0.0f);
  glm::vec4 sun_direction_shadows = glm::vec4(0.0f, 1.0f, 0.0f, 0.0f);
  glm::vec4 sun_color_normal_mapping = glm::vec4(1.0f);
  glm::vec4 sky_ambient_snow = glm::vec4(0.0f);
  glm::vec4 ground_ambient = glm::vec4(0.0f);
  glm::vec4 fog_density = glm::vec4(0.0f);
  // xy: direction, z: strength, w: number of foliage interactors
  glm::vec4 wind = glm::vec4(0.0f);
  glm::vec4 viewport = glm::vec4(1.0f);
  glm::vec4 world_map = glm::vec4(0.0f);
  glm::vec4 shadow_settings = glm::vec4(0.0f);
  // Mist low over the ground (world::GroundFog), x: extinction per unit (0: no
  // ground fog), y: height of the layer, z: distance it is drawn to
  glm::vec4 ground_fog = glm::vec4(0.0f);
  // The field of the stirred up ground fog, xy: world position (xz) of its
  // corner, z: its size, w: 1 / size
  glm::vec4 ground_fog_field = glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
  // The sky (world::Atmosphere), the defaults are a sunny day. xyz: towards the
  // sun, also below the horizon
  glm::vec4 sun_position = glm::vec4(0.0f, 1.0f, 0.0f, 1.0f);
  // xyz: towards the moon, w: its brightness
  glm::vec4 moon_position = glm::vec4(0.0f, -1.0f, 0.0f, 0.0f);
  // The color above, w: brightness of the stars, and at the horizon
  glm::vec4 sky_zenith = glm::vec4(0.045f, 0.13f, 0.42f, 0.0f);
  glm::vec4 sky_horizon = glm::vec4(0.40f, 0.56f, 0.86f, 0.0f);
  // The haze at the horizon below the sun and across from it
  glm::vec4 sky_warm_horizon = glm::vec4(1.30f, 0.74f, 0.36f, 0.0f);
  glm::vec4 sky_pink_horizon = glm::vec4(0.86f, 0.60f, 0.70f, 0.0f);
  // The light that the air scatters around the sun, and the light on the clouds
  glm::vec4 sun_glow = glm::vec4(5.6f, 4.368f, 2.8f, 0.0f);
  glm::vec4 cloud_light = glm::vec4(1.0f, 1.0f, 1.0f, 0.0f);
  // xyz: center of the body, w: its radius
  glm::vec4 foliage_interactors[kMaxFoliageInteractors] = {};
  // x: how far the plants are pushed aside (1: fully), yz: motion (xz, 1:
  // running)
  glm::vec4 foliage_pushes[kMaxFoliageInteractors] = {};
};
static_assert(sizeof(FrameUniforms) ==
                  8 * 64 + 22 * 16 + 2 * kMaxFoliageInteractors * 16,
              "FrameUniforms must match the uniform block Frame (std140)");

/**
 * Uniform buffer with the FrameUniforms, bound to binding point 0
 */
class FrameUniformBuffer {
 public:
  static const GLuint kBinding = 0;
  FrameUniformBuffer();

  void Upload(const FrameUniforms& uniforms);
  void Bind() const;

 private:
  GlBuffer buffer_;
};
}  // namespace render
}  // namespace bibo

#endif  // BIBO_RENDER_FRAMEUNIFORMS_HPP_
