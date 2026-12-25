#include <GL/glew.h>

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <catch2/matchers/catch_matchers_container_properties.hpp>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>

#include "Render/FrameUniforms.hpp"
#include "Render/RenderUtil.hpp"
#include "TestSupport.hpp"
#include "World/MaterialTextures.hpp"
#include "World/SkyRenderer.hpp"
#include "World/TerrainRenderer.hpp"
#include "World/VegetationMeshes.hpp"
#include "World/WaterRenderer.hpp"
#include "World/WaterWaves.hpp"
#include "World/World.hpp"

using bibo::test::AssetWorkingDirectory;
using bibo::test::GlContext;
using bibo::world::Atmosphere;
using bibo::world::BuildModel;
using bibo::world::ChunkKey;
using bibo::world::ChunkMesh;
using bibo::world::kMaterialLayerCount;
using bibo::world::kMaterialRock;
using bibo::world::kMaterialSnow;
using bibo::world::kModelCount;
using bibo::world::kVegetationGrass;
using bibo::world::MaterialTextures;
using bibo::world::Model;
using bibo::world::ModelHeight;
using bibo::world::ModelRadius;
using bibo::world::SkyRenderer;
using bibo::world::TerrainRenderer;
using bibo::world::TerrainVertex;
using bibo::world::VegetationMesh;
using bibo::world::VegetationVertex;

namespace {
struct Statistics {
  glm::vec3 average = glm::vec3(0.0f);
  float variation = 0.0f;  // standard deviation of the brightness
};

Statistics ComputeStatistics(const std::vector<float>& rgba) {
  Statistics result;
  std::size_t count = rgba.size() / 4;
  double sum = 0.0, squares = 0.0;
  for (std::size_t i = 0; i < count; ++i) {
    glm::vec3 color(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]);
    result.average += color / static_cast<float>(count);
    float brightness = (color.r + color.g + color.b) / 3.0f;
    sum += brightness;
    squares += brightness * brightness;
  }
  double mean = sum / static_cast<double>(count);
  result.variation = static_cast<float>(std::sqrt(
      std::max(0.0, squares / static_cast<double>(count) - mean * mean)));
  return result;
}

/**
 * The texels of a layer of a texture array (an sRGB texture is converted to
 * linear colors)
 */
std::vector<float> ReadLayer(GLuint texture, int size, int index, bool srgb) {
  std::vector<float> all(static_cast<std::size_t>(size) * size * 4 *
                         kMaterialLayerCount);
  glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
  glGetTexImage(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA, GL_FLOAT, all.data());
  glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
  auto first =
      all.begin() + static_cast<std::ptrdiff_t>(index) * size * size * 4;
  std::vector<float> texels(
      first, first + static_cast<std::ptrdiff_t>(size) * size * 4);
  for (std::size_t i = 0; srgb && i < texels.size(); ++i) {
    if (i % 4 != 3) {
      texels[i] = std::pow(texels[i], 2.2f);
    }
  }
  return texels;
}
}  // namespace

TEST_CASE(
    "The materials of the world are generated with color, roughness and a "
    "normal map",
    "[gl][world]") {
  GlContext gl;
  AssetWorkingDirectory assets;
  const int size = 64;
  MaterialTextures materials(size);
  REQUIRE(gl.Errors().empty());

  const int index = GENERATE(range(0, static_cast<int>(kMaterialLayerCount)));
  CAPTURE(index);
  Statistics albedo =
      ComputeStatistics(ReadLayer(materials.GetAlbedo(), size, index, true));
  std::vector<float> normals =
      ReadLayer(materials.GetNormal(), size, index, false);
  Statistics normal = ComputeStatistics(normals);
  CAPTURE(albedo.average, albedo.variation, normal.average);

  // A pattern, not a plain color
  CHECK(albedo.variation > 0.005f);
  // Physically plausible colors: no material is darker than charcoal or
  // brighter than snow
  CHECK(albedo.average.r + albedo.average.g + albedo.average.b > 0.02f);
  CHECK(glm::all(glm::lessThan(albedo.average, glm::vec3(0.95f))));
  // Tangent space normals point mostly away from the surface: x and y about 0
  // (0.5 stored)
  CHECK(std::abs(normal.average.r - 0.5f) < 0.1f);
  CHECK(std::abs(normal.average.g - 0.5f) < 0.1f);
  for (std::size_t i = 0; i < normals.size(); i += 4) {
    glm::vec2 xy(normals[i] * 2.0f - 1.0f, normals[i + 1] * 2.0f - 1.0f);
    REQUIRE(glm::length(xy) <= 1.01f);
    REQUIRE(normals[i + 3] > 0.3f);  // ambient occlusion
  }
  if (index == kMaterialSnow) {
    CHECK(albedo.average.b > 0.6f);  // bright, a bit blue
  }
  if (index == kMaterialRock) {
    CHECK(albedo.average.g < 0.3f);  // dark granite
  }
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
}

TEST_CASE(
    "The sky is blue above and the sun light comes from above the horizon",
    "[gl][world]") {
  GlContext gl;
  AssetWorkingDirectory assets;
  Atmosphere atmosphere = Atmosphere::PolarDay();
  CHECK(atmosphere.to_sun.y > 0.3f);
  CHECK(atmosphere.to_sun.y < 0.7f);  // low, polar sun

  bibo::render::FrameUniformBuffer frame;
  bibo::render::FrameUniforms uniforms;
  uniforms.sun_direction_shadows = glm::vec4(atmosphere.to_sun, 1.0f);
  uniforms.sun_color_normal_mapping = glm::vec4(atmosphere.sun_color, 1.0f);
  uniforms.ground_ambient.w = atmosphere.aurora_intensity;
  uniforms.wind = glm::vec4(atmosphere.wind_direction, 1.0f, 0.0f);
  frame.Upload(uniforms);
  frame.Bind();
  SkyRenderer sky(true);
  sky.Update();
  REQUIRE(gl.Errors().empty());

  // Faces of the cube map: +x, -x, +y, -y, +z, -z
  auto face = [&](int index) {
    GLint size = 0;
    glBindTexture(GL_TEXTURE_CUBE_MAP, sky.GetEnvironment());
    glGetTexLevelParameteriv(GL_TEXTURE_CUBE_MAP_POSITIVE_X + index, 0,
                             GL_TEXTURE_WIDTH, &size);
    std::vector<float> pixels(static_cast<std::size_t>(size) * size * 4);
    glGetTexImage(GL_TEXTURE_CUBE_MAP_POSITIVE_X + index, 0, GL_RGBA, GL_FLOAT,
                  pixels.data());
    return ComputeStatistics(pixels).average;
  };
  glm::vec3 up = face(2), down = face(3);
  CAPTURE(up, down);
  CHECK(up.b > up.r);
  CHECK(up.b > 0.1f);  // a bright day
  CHECK(down.r + down.g + down.b < up.r + up.g + up.b);
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
}

TEST_CASE("The blurred levels of every face of the sky follow the face",
          "[gl][world]") {
  GlContext gl;
  AssetWorkingDirectory assets;
  Atmosphere atmosphere = Atmosphere::PolarDay();
  bibo::render::FrameUniformBuffer frame;
  bibo::render::FrameUniforms uniforms;
  uniforms.sun_direction_shadows = glm::vec4(atmosphere.to_sun, 1.0f);
  uniforms.sun_color_normal_mapping = glm::vec4(atmosphere.sun_color, 1.0f);
  uniforms.wind = glm::vec4(atmosphere.wind_direction, 1.0f, 0.0f);
  frame.Upload(uniforms);
  frame.Bind();
  SkyRenderer sky(true);
  sky.Update();  // all faces

  // The average color of a mip level of a face
  auto average = [&](int face, int level) {
    GLint size = 0;
    glBindTexture(GL_TEXTURE_CUBE_MAP, sky.GetEnvironment());
    glGetTexLevelParameteriv(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, level,
                             GL_TEXTURE_WIDTH, &size);
    std::vector<float> pixels(static_cast<std::size_t>(size) * size * 4);
    glGetTexImage(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, level, GL_RGBA,
                  GL_FLOAT, pixels.data());
    return ComputeStatistics(pixels).average;
  };
  GLint size = 0;
  glBindTexture(GL_TEXTURE_CUBE_MAP, sky.GetEnvironment());
  glGetTexLevelParameteriv(GL_TEXTURE_CUBE_MAP_POSITIVE_X, 0, GL_TEXTURE_WIDTH,
                           &size);
  const int last_level = static_cast<int>(std::log2(size));
  const glm::vec3 before = average(4, 0);

  // The sun moves: one face after the other is rendered again, the others keep
  // their levels
  uniforms.sun_direction_shadows =
      glm::vec4(glm::normalize(glm::vec3(-0.3f, 0.9f, 0.2f)), 1.0f);
  uniforms.sun_position = uniforms.sun_direction_shadows;
  frame.Upload(uniforms);
  for (int update = 0; update < 6; ++update) {
    sky.Update();
  }
  REQUIRE(glm::length(average(4, 0) - before) > 0.01f);
  for (int face = 0; face < 6; ++face) {
    glm::vec3 face_average = average(face, 0),
              blurred = average(face, last_level);
    CAPTURE(face, face_average, blurred);
    CHECK(glm::length(blurred - face_average) <
          0.02f * glm::length(face_average) + 1e-3f);
  }
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
}

TEST_CASE("Every vegetation model has levels of detail with fewer triangles",
          "[world][vegetation]") {
  // No graphics needed: the meshes are generated on the CPU
  const int model = GENERATE(range(0, kModelCount));
  CAPTURE(model);
  std::vector<VegetationMesh> lods = BuildModel(static_cast<Model>(model));
  REQUIRE_FALSE(lods.empty());
  REQUIRE(lods.size() <= 3);
  for (std::size_t lod = 0; lod < lods.size(); ++lod) {
    const VegetationMesh& mesh = lods[lod];
    CAPTURE(lod, mesh.vertices.size(), mesh.indices.size());
    REQUIRE(mesh.indices.size() % 3 == 0);
    REQUIRE_FALSE(mesh.indices.empty());
    for (std::uint32_t index : mesh.indices) {
      REQUIRE(index < mesh.vertices.size());
    }
    if (lod > 0) {
      CHECK(mesh.indices.size() < lods[lod - 1].indices.size());
    }
    // About as large as the scattering expects
    CHECK(mesh.radius > 0.3f * ModelRadius(static_cast<Model>(model)));
    CHECK(mesh.radius < 1.5f * (ModelHeight(static_cast<Model>(model)) +
                                ModelRadius(static_cast<Model>(model))));
    for (const VegetationVertex& vertex : mesh.vertices) {
      REQUIRE(std::abs(glm::length(vertex.normal) - 1.0f) < 0.01f);
      REQUIRE(vertex.parameters[0] <= kVegetationGrass);
    }
  }
}

TEST_CASE(
    "A chunk fades from its old level of detail to the new one instead of "
    "popping",
    "[gl][world]") {
  GlContext gl;
  // the renderer loads its shaders relative to the working directory
  AssetWorkingDirectory assets;
  TerrainRenderer terrain;
  const ChunkKey key = {1, 0, 2};
  auto mesh = [&](int lod) {
    auto chunk = std::make_shared<ChunkMesh>();
    chunk->key = key;
    chunk->lod = lod;
    for (glm::vec3 position :
         {glm::vec3(32.0f, 1.0f, 64.0f), glm::vec3(64.0f, 1.0f, 64.0f),
          glm::vec3(32.0f, 1.0f, 96.0f)}) {
      TerrainVertex vertex = {};
      vertex.position = position;
      vertex.normal = glm::vec3(0.0f, 1.0f, 0.0f);
      chunk->vertices.push_back(vertex);
    }
    chunk->indices = {0, 2, 1};
    chunk->surface_index_count = 3;
    chunk->bounds = ChunkBox(key);
    return std::shared_ptr<const ChunkMesh>(chunk);
  };

  // Loading: a new chunk, and one that changes in the same moment, just appear
  terrain.Apply({key, mesh(2)}, 1.0f);
  terrain.Apply({key, mesh(1)}, 1.0f);
  CHECK(terrain.GetChunkCount() == 1);
  CHECK(terrain.GetFadingCount() == 0);

  terrain.Apply({key, mesh(0)}, 2.0f);
  CHECK(terrain.GetChunkCount() == 1);
  CHECK(terrain.GetFadingCount() == 1);
  // Both meshes are drawn while it fades, the old one is released afterwards
  terrain.Draw(nullptr, 2.0f + 0.5f * TerrainRenderer::kFadeTime,
               glm::vec3(0.0f));
  CHECK(terrain.GetDrawnTriangles() == 2);
  CHECK(terrain.GetFadingCount() == 1);
  terrain.Draw(nullptr, 2.0f + TerrainRenderer::kFadeTime, glm::vec3(0.0f));
  CHECK(terrain.GetDrawnTriangles() == 1);
  CHECK(terrain.GetFadingCount() == 0);

  // A chunk without a surface is removed at once
  terrain.Apply({key, mesh(1)}, 5.0f);
  terrain.Apply({key, nullptr}, 5.5f);
  CHECK(terrain.GetChunkCount() == 0);
  CHECK(terrain.GetFadingCount() == 0);
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
}

TEST_CASE("The water surface is closed from the camera to the horizon",
          "[gl][world][water]") {
  const int width = 800, height = 600;
  GlContext gl(width, height);
  AssetWorkingDirectory assets;
  Atmosphere atmosphere = Atmosphere::PolarDay();
  bibo::world::OceanWaves waves(atmosphere.wind_direction);
  bibo::render::FrameUniformBuffer frame;
  bibo::render::FrameUniforms uniforms;
  uniforms.sun_direction_shadows = glm::vec4(atmosphere.to_sun, 0.0f);
  uniforms.sun_color_normal_mapping = glm::vec4(atmosphere.sun_color, 1.0f);
  // The world map: the open sea everywhere, deep and with the full swell (one
  // texel, the sea level is 0)
  uniforms.world_map = glm::vec4(0.0f, 0.0f, 1.0f, 0.0f);
  frame.Upload(uniforms);
  frame.Bind();
  SkyRenderer sky(true);
  sky.Update();
  GLuint map = 0;
  glGenTextures(1, &map);
  glActiveTexture(GL_TEXTURE0 + bibo::render::texture_unit::kWorldMap);
  glBindTexture(GL_TEXTURE_2D, map);
  const GLfloat open_sea[4] = {-40.0f, -1e6f, 0.0f, 1.0f};
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 1, 1, 0, GL_RGBA, GL_FLOAT,
               open_sea);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glActiveTexture(GL_TEXTURE0);

  // Offscreen (the window is hidden, its pixels are not defined)
  GLuint framebuffer = 0, renderbuffers[2] = {};
  glGenFramebuffers(1, &framebuffer);
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  glGenRenderbuffers(2, renderbuffers);
  glBindRenderbuffer(GL_RENDERBUFFER, renderbuffers[0]);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                            GL_RENDERBUFFER, renderbuffers[0]);
  glBindRenderbuffer(GL_RENDERBUFFER, renderbuffers[1]);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                            GL_RENDERBUFFER, renderbuffers[1]);
  REQUIRE(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
  glViewport(0, 0, width, height);
  glEnable(GL_DEPTH_TEST);

  // Looking down at the sea from different heights, so that the borders
  // between all levels of the mesh and the rim around them are in view, but
  // not the horizon: every pixel is water
  const struct View {
    float height, distance, field_of_view;
  } views[] = {
      {8.0f, 14.0f, 50.0f}, {60.0f, 150.0f, 30.0f}, {150.0f, 900.0f, 10.0f}};
  bool low_detail = GENERATE(false, true);
  CAPTURE(low_detail);
  bibo::world::WaterRenderer water(waves, low_detail);
  std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height *
                                    4);
  for (const View& view : views) {
    // The camera moves on (the levels move in steps) and turns, the waves run
    for (int i = 0; i < 12; ++i) {
      float f = static_cast<float>(i);
      glm::vec3 eye(137.0f + 0.37f * f, view.height, -52.0f - 0.61f * f);
      glm::vec3 target =
          eye + glm::vec3(std::cos(0.9f * f) * view.distance, -view.height,
                          std::sin(0.9f * f) * view.distance);
      uniforms.view = glm::lookAt(eye, target, glm::vec3(0.0f, 1.0f, 0.0f));
      uniforms.projection =
          glm::perspective(glm::radians(view.field_of_view),
                           static_cast<float>(width) / height, 0.5f, 6000.0f);
      uniforms.view_projection = uniforms.projection * uniforms.view;
      uniforms.inverse_view_projection = glm::inverse(uniforms.view_projection);
      uniforms.camera_position_time = glm::vec4(eye, 3.0f + 0.7f * f);
      frame.Upload(uniforms);
      sky.Bind();
      glClearColor(1.0f, 0.0f, 1.0f, 1.0f);
      glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
      water.Draw(false, eye);
      glPixelStorei(GL_PACK_ALIGNMENT, 1);
      glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE,
                   pixels.data());
      int gaps = 0;
      for (std::size_t p = 0; p < pixels.size(); p += 4) {
        gaps += pixels[p] == 255 && pixels[p + 1] == 0 && pixels[p + 2] == 255
                    ? 1
                    : 0;
      }
      CAPTURE(view.height, i);
      REQUIRE(gaps == 0);
    }
  }
  CHECK(water.GetDrawnTriangles() > 10000);
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());

  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glDeleteRenderbuffers(2, renderbuffers);
  glDeleteFramebuffers(1, &framebuffer);
  glDeleteTextures(1, &map);
}
