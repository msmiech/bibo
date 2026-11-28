#include <GL/glew.h>

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_container_properties.hpp>
#include <cmath>
#include <vector>

#include "Render/FrameUniforms.hpp"
#include "TestSupport.hpp"
#include "World/GroundFog.hpp"
#include "World/GroundFogRenderer.hpp"

using bibo::test::AssetWorkingDirectory;
using bibo::test::GlContext;
using bibo::world::GroundFog;
using bibo::world::GroundFogRenderer;
using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
const float kStep = 1.0f / 30.0f;

/**
 * Flat ground at the height 0, the top of the fog above it everywhere
 */
GLuint FlatWorldMap(float fog_top) {
  const vec4 texels[4] = {
      vec4(0.0f, -1e6f, 0.0f, fog_top), vec4(0.0f, -1e6f, 0.0f, fog_top),
      vec4(0.0f, -1e6f, 0.0f, fog_top), vec4(0.0f, -1e6f, 0.0f, fog_top)};
  GLuint texture;
  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 2, 2, 0, GL_RGBA, GL_FLOAT,
               texels);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glBindTexture(GL_TEXTURE_2D, 0);
  return texture;
}

struct Field {
  vec2 origin;
  std::vector<vec4> texels;

  /**
   * The state of the fog over a point of the ground (xz)
   */
  vec4 At(vec2 position) const {
    float texel = GroundFog::kFieldExtent / GroundFog::kFieldTexels;
    glm::ivec2 index =
        glm::clamp(glm::ivec2(glm::floor((position - origin) / texel)), 0,
                   GroundFog::kFieldTexels - 1);
    return texels[static_cast<std::size_t>(index.y) * GroundFog::kFieldTexels +
                  index.x];
  }
  float MaxCleared() const {
    float most = 0.0f;
    for (const vec4& texel : texels) {
      most = std::max(most, texel.z);
    }
    return most;
  }
  float MaxSpeed() const {
    float most = 0.0f;
    for (const vec4& texel : texels) {
      most = std::max(most, glm::length(vec2(texel)));
    }
    return most;
  }
};

Field ReadField(const GroundFog& fog, const GroundFogRenderer& renderer) {
  Field field;
  field.origin = fog.GetFieldOrigin();
  field.texels.resize(static_cast<std::size_t>(GroundFog::kFieldTexels) *
                      GroundFog::kFieldTexels);
  glBindTexture(GL_TEXTURE_2D, renderer.GetFieldTexture());
  glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, field.texels.data());
  glBindTexture(GL_TEXTURE_2D, 0);
  return field;
}
}  // namespace

TEST_CASE(
    "The bear pushes the ground fog away, leaves a wake when it runs and the "
    "fog flows back in",
    "[gl][fog]") {
  GlContext gl;
  AssetWorkingDirectory assets;
  // The shader reads the layer of the fog and the world map from the frame
  bibo::render::FrameUniformBuffer frame_buffer;
  bibo::render::FrameUniforms uniforms;
  uniforms.world_map = vec4(-500.0f, -500.0f, 1000.0f, -5.0f);
  uniforms.ground_fog = vec4(GroundFog::kDensity, GroundFog::kLayerHeight,
                             GroundFog::kDrawDistance, 0.0f);
  frame_buffer.Upload(uniforms);
  frame_buffer.Bind();
  GLuint world_map = FlatWorldMap(GroundFog::kTopHeight);
  GroundFog fog;
  GroundFogRenderer renderer;

  vec3 bear(0.0f, 0.5f, 0.0f);
  auto run = [&](float seconds, vec2 velocity, bool present = true) {
    for (float t = 0.0f; t < seconds; t += kStep) {
      bear += vec3(velocity.x, 0.0f, velocity.y) * kStep;
      fog.Update(kStep, {{bear, 1.3f, present}}, bear);
      renderer.Step(fog, world_map);
    }
  };

  // Standing: the fog is pushed away where the bear is, it is calm further away
  run(1.0f, vec2(0.0f));
  Field field = ReadField(fog, renderer);
  CAPTURE(field.At(vec2(0.0f)), field.At(vec2(10.0f, 0.0f)));
  CHECK(field.At(vec2(0.0f)).z > 0.9f);
  CHECK(field.At(vec2(0.0f)).w > 0.1f);
  CHECK(field.At(vec2(10.0f, 0.0f)).z < 0.01f);
  CHECK(glm::length(vec2(field.At(vec2(10.0f, 0.0f)))) < 0.01f);

  // Running along +x: a wake behind the bear, the fog is dragged along, ahead
  // of it the fog is still there
  run(1.5f, vec2(6.0f, 0.0f));
  field = ReadField(fog, renderer);
  vec2 here(bear.x, bear.z);
  CAPTURE(here, field.At(here - vec2(3.0f, 0.0f)), field.At(here),
          field.At(here + vec2(4.0f, 0.0f)));
  CHECK(field.At(here - vec2(3.0f, 0.0f)).z > 0.3f);
  CHECK(field.At(here - vec2(1.0f, 0.0f)).x > 1.0f);
  CHECK(field.At(here + vec2(4.0f, 0.0f)).z < 0.1f);

  // The bear is gone: after a while the fog has flowed back in and is calm
  run(12.0f, vec2(0.0f), false);
  field = ReadField(fog, renderer);
  CHECK(field.MaxCleared() < 0.05f);
  CHECK(field.MaxSpeed() < 0.1f);

  // High above the fog (a jump) it does not push it away
  bear.y = 6.0f;
  run(1.0f, vec2(0.0f));
  field = ReadField(fog, renderer);
  CHECK(field.MaxCleared() < 0.05f);

  glDeleteTextures(1, &world_map);
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
}
