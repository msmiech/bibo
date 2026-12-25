#include "World.hpp"

#include <assimp/scene.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <utility>

#include "../Render/RenderUtil.hpp"
#include "../Util/Console.hpp"
#include "GroundFogRenderer.hpp"
#include "MaterialTextures.hpp"
#include "Parallel.hpp"
#include "SkyRenderer.hpp"
#include "TerrainRenderer.hpp"
#include "VegetationRenderer.hpp"
#include "WaterRenderer.hpp"

namespace bibo::world {

namespace {
const char* const kTerrainNode = "Boden";
const char* const kWaterNode = "Water";
const float kDefaultSeaLevel = -0.48f;
// The ripples around the bear: cells per side of their window, size of a cell
const int kRippleCells = 256, kRippleCellsLowDetail = 128;
const float kRippleCellSize = 0.25f;

WorldStreamer::Settings StreamerSettings(int level) {
  WorldStreamer::Settings settings;
  const float lod_distances[3][3] = {
      {32.0f, 72.0f, 150.0f}, {48.0f, 100.0f, 210.0f}, {64.0f, 136.0f, 280.0f}};
  const float small_radius[3] = {40.0f, 56.0f, 72.0f};
  level = std::clamp(level, 0, 2);
  std::copy(lod_distances[level], lod_distances[level] + 3,
            settings.lod_distances);
  settings.small_radius = small_radius[level];
  return settings;
}

float VegetationDetail(int level) {
  const float detail[3] = {0.5f, 0.75f, 1.0f};
  return detail[std::clamp(level, 0, 2)];
}
}  // namespace

World::World(const aiScene& track, glm::vec2 start, glm::vec2 start_direction,
             const std::vector<glm::vec2>& checkpoints,
             const std::vector<KeepClear>& keep_clear,
             physics::PhysicsWorld* physics_world)
    : atmosphere_(DayCycle::AtmosphereAt(DayCycle::kMorning)),
      wind_(atmosphere_.wind_direction, atmosphere_.wind_strength),
      waves_(atmosphere_.wind_direction),
      low_detail_(render::IsSoftwareRenderer()) {
  std::vector<glm::vec3> vertices;
  std::vector<unsigned int> indices;
  if (!TrackTerrain::LoadNodeMesh(track, kTerrainNode, vertices, indices)) {
    util::FatalError(std::string("The track has no terrain (node ") +
                     kTerrainNode + ")");
  }
  WorldGenerator::Description description;
  description.track = std::make_unique<TrackTerrain>(vertices, indices);
  description.start = start;
  description.start_direction = start_direction;
  description.checkpoints = checkpoints;
  description.keep_clear = keep_clear;
  // The water of the track is the sea level
  glm::vec3 water_center;
  float water_radius;
  description.sea_level =
      TrackTerrain::NodeSphere(track, kWaterNode, water_center, water_radius)
          ? water_center.y
          : kDefaultSeaLevel;
  generator_ = std::make_unique<WorldGenerator>(std::move(description));

  if (low_detail_) {
    detail_level_ = 0;
    std::cout << "Software rendering: the world is drawn with less detail"
              << std::endl;
  }
  streamer_ = std::make_unique<WorldStreamer>(*generator_, physics_world,
                                              StreamerSettings(detail_level_));
  materials_ = std::make_unique<MaterialTextures>(low_detail_ ? 256 : 512);
  sky_ = std::make_unique<SkyRenderer>(low_detail_);
  terrain_ = std::make_unique<TerrainRenderer>();
  vegetation_ =
      std::make_unique<VegetationRenderer>(VegetationDetail(detail_level_));
  water_ = std::make_unique<WaterRenderer>(waves_, low_detail_);
  snow_ = std::make_unique<SnowRenderer>(low_detail_ ? 2500 : 16000);
  ground_fog_renderer_ = std::make_unique<GroundFogRenderer>();
  CreateWorldMap();
  ripples_ = std::make_unique<WaterRipples>(
      low_detail_ ? kRippleCellsLowDetail : kRippleCells, kRippleCellSize,
      [this](glm::vec2 position) { return water_map_.Depth(position); });
}

World::~World() {
  streamer_.reset();  // first, its threads use the generator
}

void World::CreateWorldMap() {
  // Top view of the island: the height of the ground, the top of the cave roofs
  // (no snow below), the coast (foam) and how much of the swell of the sea
  // reaches the place (the game uses the same heights and swell: WaterMap).
  // Beside it the same view of the height of the top of the ground fog.
  const int size = low_detail_ ? 256 : 512;
  Box bounds = generator_->GetBounds();
  world_map_origin_ = glm::vec2(bounds.minimum.x, bounds.minimum.z);
  world_map_size_ = std::max(bounds.maximum.x - bounds.minimum.x,
                             bounds.maximum.z - bounds.minimum.z);
  std::vector<glm::vec4> texels(static_cast<std::size_t>(size) * size);
  std::vector<float> inlands(texels.size());
  ParallelFor(size, [&](int row) {
    for (int column = 0; column < size; ++column) {
      glm::vec2 position =
          world_map_origin_ +
          (glm::vec2(static_cast<float>(column), static_cast<float>(row)) +
           0.5f) *
              (world_map_size_ / static_cast<float>(size));
      float inland, cliff;
      generator_->Coast(position, inland, cliff);
      float coastal = 1.0f - glm::smoothstep(8.0f, 40.0f, std::abs(inland));
      float height = generator_->Height(position);
      std::size_t index = static_cast<std::size_t>(row) * size + column;
      texels[index] =
          glm::vec4(height, generator_->CaveRoofTop(position), coastal,
                    WaterMap::SwellAt(*generator_, position, height,
                                      atmosphere_.wind_direction));
      inlands[index] = inland;
    }
  });
  std::vector<float> ground(texels.size()), swell(texels.size());
  for (std::size_t i = 0; i < texels.size(); ++i) {
    ground[i] = texels[i].r;
    swell[i] = texels[i].a;
  }
  water_map_ =
      WaterMap(world_map_origin_, world_map_size_, size,
               generator_->GetSeaLevel(), std::move(ground), std::move(swell));

  // The top of the ground fog: it gathers where the ground is lower than around
  // it, level over the lowest ground close by (smoothed)
  auto cells = [&](float distance) {
    return std::max(
        1, static_cast<int>(std::round(distance * static_cast<float>(size) /
                                       world_map_size_)));
  };
  std::vector<float> heights(texels.size());
  for (std::size_t i = 0; i < texels.size(); ++i) {
    heights[i] = std::max(texels[i].r, generator_->GetSeaLevel());
  }
  std::vector<float> surroundings =
      GroundFog::Surroundings(heights, size, cells(24.0f));
  std::vector<float> lowest = GroundFog::Surroundings(
      GroundFog::Lowest(heights, size, cells(6.0f)), size, cells(4.0f));
  std::vector<float> fog_top(texels.size());
  for (std::size_t i = 0; i < texels.size(); ++i) {
    float amount =
        GroundFog::Amount(heights[i], surroundings[i], inlands[i],
                          generator_->GetSeaLevel(), texels[i].g > texels[i].r);
    fog_top[i] = GroundFog::Top(lowest[i], amount);
  }
  glBindTexture(GL_TEXTURE_2D, ground_fog_top_);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, size, size, 0, GL_RED, GL_FLOAT,
               fog_top.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  glBindTexture(GL_TEXTURE_2D, world_map_);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, size, size, 0, GL_RGBA, GL_FLOAT,
               texels.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);
}

void World::Update(float time_delta, glm::vec3 camera, glm::vec3 bear,
                   const std::vector<FoliageInteraction::Body>& bodies) {
  time_ += time_delta;
  wind_.Update(time_delta);
  foliage_.Update(time_delta, bodies, camera);
  ground_fog_.Update(time_delta, bodies, bear);
  ripples_->Update(time_delta, glm::vec2(bear.x, bear.z));
  streamer_->Update(camera, bear);
  for (const WorldStreamer::MeshUpdate& update : streamer_->TakeMeshUpdates()) {
    terrain_->Apply(update, time_);
  }
  for (const WorldStreamer::VegetationUpdate& update :
       streamer_->TakeVegetationUpdates()) {
    vegetation_->Apply(update);
  }
}

void World::FinishLoading(glm::vec3 camera, glm::vec3 bear,
                          float timeout_seconds) {
  streamer_->EnsureCollision(bear, 12.0f);
  if (!streamer_->Finish(camera, bear, timeout_seconds)) {
    std::cout << "Part of the world is still loading, it is streamed while the "
                 "game runs"
              << std::endl;
  }
  Update(0.0f, camera, bear);
  Statistics statistics = GetStatistics();
  std::cout << "World: " << statistics.streaming.chunks << " chunks ("
            << statistics.streaming.chunks_at_lod[0] << " in full detail), "
            << statistics.instances << " plants and stones, "
            << statistics.streaming.collision_bodies << " collision bodies"
            << std::endl;
}

void World::EnsureCollision(glm::vec3 bear, glm::vec3 camera) {
  streamer_->EnsureCollision(bear, 12.0f);
  Update(0.0f, camera, bear);
}

float World::GetWaterHeight(glm::vec2 position) const {
  return generator_->GetSeaLevel() + waves_.Height(position, time_, water_map_);
}

void World::DisturbWater(glm::vec2 position, float radius, float amount) {
  ripples_->Disturb(position, radius, amount);
}

void World::FillFrameUniforms(render::FrameUniforms& uniforms) const {
  uniforms.camera_position_time.w = time_;
  uniforms.sun_direction_shadows = glm::vec4(glm::normalize(atmosphere_.to_sun),
                                             uniforms.sun_direction_shadows.w);
  uniforms.sun_color_normal_mapping =
      glm::vec4(atmosphere_.sun_color, uniforms.sun_color_normal_mapping.w);
  uniforms.sky_ambient_snow =
      glm::vec4(0.45f, 0.55f, 0.7f, atmosphere_.snow_on_objects);
  // Sunlight that the ground and the rocks scatter back into the shade
  uniforms.ground_ambient =
      glm::vec4(0.06f * atmosphere_.sun_color, atmosphere_.aurora_intensity);
  uniforms.fog_density =
      glm::vec4(atmosphere_.fog_density, atmosphere_.fog_falloff,
                generator_->GetSeaLevel(), atmosphere_.fog_maximum);
  uniforms.wind = glm::vec4(wind_.GetDirection(), wind_.GetStrength(), 0.0f);
  uniforms.sun_position =
      glm::vec4(glm::normalize(atmosphere_.sun_position), 1.0f);
  uniforms.moon_position =
      glm::vec4(glm::normalize(atmosphere_.moon_position), atmosphere_.moon);
  uniforms.sky_zenith = glm::vec4(atmosphere_.zenith, atmosphere_.stars);
  uniforms.sky_horizon = glm::vec4(atmosphere_.horizon, 0.0f);
  uniforms.sky_warm_horizon = glm::vec4(atmosphere_.warm_horizon, 0.0f);
  uniforms.sky_pink_horizon = glm::vec4(atmosphere_.pink_horizon, 0.0f);
  uniforms.sun_glow = glm::vec4(atmosphere_.sun_glow, 0.0f);
  uniforms.cloud_light = glm::vec4(atmosphere_.cloud_light, 0.0f);
  foliage_.FillFrameUniforms(uniforms);
  ground_fog_.FillFrameUniforms(uniforms);
  uniforms.ground_fog.x *= atmosphere_.ground_fog;
  uniforms.world_map =
      glm::vec4(world_map_origin_, world_map_size_, generator_->GetSeaLevel());
  uniforms.shadow_settings.y = atmosphere_.fog_sun_scattering;
}

void World::SetAtmosphere(const Atmosphere& atmosphere) {
  // A step of the clock changes the sky a little, one face of its cube map per
  // frame follows. After a jump (e.g. a new game) all of it is new.
  const float jump = 0.02f;
  if (glm::distance(atmosphere.sun_position, atmosphere_.sun_position) > jump) {
    sky_->Invalidate();
  }
  atmosphere_ = atmosphere;
}

void World::PrepareFrame() {
  sky_->Update();
  ground_fog_renderer_->Step(ground_fog_, ground_fog_top_);
}

void World::BindGroundFog() const {
  sky_->Bind();
  ground_fog_renderer_->Bind();
  glActiveTexture(GL_TEXTURE0 + render::texture_unit::kGroundFogTop);
  glBindTexture(GL_TEXTURE_2D, ground_fog_top_);
  glActiveTexture(GL_TEXTURE0);
}

void World::BindTextures() const {
  materials_->Bind();
  sky_->Bind();
  glActiveTexture(GL_TEXTURE0 + render::texture_unit::kWorldMap);
  glBindTexture(GL_TEXTURE_2D, world_map_);
  glActiveTexture(GL_TEXTURE0);
}

void World::DrawShadows(const render::ShadowCascade& cascade,
                        glm::vec3 camera) {
  terrain_->DrawShadow(cascade);
  vegetation_->DrawShadow(cascade, camera);
}

void World::DrawOpaque(const scene::ViewFrustum& frustum, glm::vec3 camera,
                       bool culling) {
  BindTextures();
  render::ScopedCapability cull_face(GL_CULL_FACE, true);
  drawn_chunks_ = terrain_->Draw(culling ? &frustum : nullptr, time_, camera);
  drawn_instances_ = vegetation_->Draw(frustum, camera);
}

void World::DrawSky() { sky_->Draw(); }

void World::DrawTransparent(bool transparency, glm::vec3 camera) {
  BindTextures();
  water_->SetRipples(*ripples_);
  water_->Draw(transparency, camera);
  snow_->Draw(wind_.GetDrift());
}

void World::SetDetail(int level) {
  if (low_detail_) {
    level = 0;
  }
  detail_level_ = std::clamp(level, 0, 2);
  streamer_->SetSettings(StreamerSettings(detail_level_));
  vegetation_->SetDetail(VegetationDetail(detail_level_));
}

World::Statistics World::GetStatistics() const {
  Statistics statistics;
  statistics.streaming = streamer_->GetStatistics();
  statistics.meshes = terrain_->GetChunkCount();
  statistics.drawn_chunks = drawn_chunks_;
  statistics.water_triangles = water_->GetDrawnTriangles();
  statistics.drawn_instances = drawn_instances_;
  statistics.instances = vegetation_->GetInstanceCount();
  return statistics;
}

}  // namespace bibo::world
