#include <GL/glew.h>

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_container_properties.hpp>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <vector>

#include "Physics/Physics.hpp"
#include "Scene/RestSpot.hpp"
#include "Scene/Scene.hpp"
#include "TestSupport.hpp"
#include "World/Landmarks.hpp"

using bibo::test::AssetPath;
using bibo::test::AssetWorkingDirectory;
using bibo::test::GlContext;

using bibo::Shader;
using bibo::physics::PhysicsWorld;
using bibo::scene::AnimalEvent;
using bibo::scene::Scene;
using bibo::scene::SceneEvent;

namespace {
/**
 * Offscreen framebuffer (the window is hidden, its pixels are not defined)
 */
class Framebuffer {
 public:
  Framebuffer(int width, int height) : width_(width), height_(height) {
    glGenFramebuffers(1, &framebuffer_);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    glGenRenderbuffers(2, renderbuffers_);
    glBindRenderbuffer(GL_RENDERBUFFER, renderbuffers_[0]);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                              GL_RENDERBUFFER, renderbuffers_[0]);
    glBindRenderbuffer(GL_RENDERBUFFER, renderbuffers_[1]);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                              GL_RENDERBUFFER, renderbuffers_[1]);
    REQUIRE(glCheckFramebufferStatus(GL_FRAMEBUFFER) ==
            GL_FRAMEBUFFER_COMPLETE);
    glViewport(0, 0, width, height);
  }

  ~Framebuffer() {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteRenderbuffers(2, renderbuffers_);
    glDeleteFramebuffers(1, &framebuffer_);
  }

  void Clear() {
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  }

  std::vector<unsigned char> Pixels() {
    std::vector<unsigned char> rgba(width_ * height_ * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width_, height_, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    return rgba;
  }

 private:
  int width_, height_;
  GLuint framebuffer_ = 0;
  GLuint renderbuffers_[2] = {};
};
}  // namespace

TEST_CASE("The bear waits at the start of the race without losing",
          "[gl][scene]") {
  GlContext gl;
  // the scene loads its files relative to the working directory
  AssetWorkingDirectory assets;
  Shader main_shader("Shader/main_shader.vert", "Shader/main_shader.frag");
  PhysicsWorld physics_world;
  Scene scene(&gl.Window(), &main_shader, &physics_world);

  // 5 seconds without input
  for (int i = 0; i < 5 * 60; ++i) {
    scene.Update(1.0f / 60.0f);
  }

  // No race without talking to the beaver, the bear is not in the water
  CHECK(scene.GetRaceQuest().GetStage() ==
        bibo::scene::RaceQuest::Stage::kIdle);
  CHECK(scene.GetRaceQuest().GetOutcome() ==
        bibo::scene::RaceQuest::Outcome::kNone);
  CHECK_FALSE(scene.IsBearInWater());

  // The checks share the scene, one after the other (building it for each of
  // them takes long, e.g. with the sanitizers of the CI) A frame is rendered
  // without OpenGL errors
  {
    // Like Main.cpp draw: shadow maps, the scene in HDR, bloom, exposure and
    // tone mapping into the framebuffer
    bibo::render::Renderer renderer(800, 600);
    Framebuffer framebuffer(800, 600);
    framebuffer.Clear();
    renderer.Render(scene.GetRenderer(), bibo::render::RenderSettings(),
                    1.0f / 60.0f);
    CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());

    // A bright day: the image is neither black nor white
    std::vector<unsigned char> pixels = framebuffer.Pixels();
    double sum = 0.0;
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
      sum += (pixels[i] + pixels[i + 1] + pixels[i + 2]) / 3.0;
    }
    double average = sum / static_cast<double>(pixels.size() / 4);
    CAPTURE(average);
    CHECK(average > 40.0);
    CHECK(average < 230.0);

    // The floor of the track at the start lies in the ground fog: without it
    // the image is different
    bibo::render::RenderSettings without_fog;
    without_fog.ground_fog = false;
    framebuffer.Clear();
    renderer.Render(scene.GetRenderer(), without_fog, 1.0f / 60.0f);
    std::vector<unsigned char> clear = framebuffer.Pixels();
    REQUIRE(clear.size() == pixels.size());
    std::size_t fogged = 0;
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
      if (std::abs(pixels[i] - clear[i]) +
              std::abs(pixels[i + 2] - clear[i + 2]) >
          6) {
        ++fogged;
      }
    }
    CAPTURE(fogged);
    CHECK(fogged > pixels.size() / 4 / 20);
    CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
  }

  // After the window changed its size the image is the same as if it always had
  // that size
  {
    Framebuffer framebuffer(400, 300);
    auto first_frame = [&](bibo::render::Renderer& renderer) {
      framebuffer.Clear();
      renderer.Render(scene.GetRenderer(), bibo::render::RenderSettings(),
                      1.0f / 60.0f);
      return framebuffer.Pixels();
    };
    bibo::render::Renderer resized(800, 600), created(400, 300);
    resized.Resize(400, 300);
    std::vector<unsigned char> pixels = first_frame(resized);
    std::vector<unsigned char> expected = first_frame(created);
    std::size_t different = 0;
    for (std::size_t i = 0; i < pixels.size(); ++i) {
      different += std::abs(pixels[i] - expected[i]) > 8 ? 1 : 0;
    }
    CAPTURE(different);
    CHECK(different < pixels.size() / 200);
    CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
  }

  // The world is only drawn where the camera looks
  {
    bibo::render::Renderer renderer(800, 600);
    Framebuffer framebuffer(800, 600);
    renderer.Render(scene.GetRenderer(), bibo::render::RenderSettings(),
                    1.0f / 60.0f);
    bibo::world::World::Statistics statistics =
        scene.GetWorld().GetStatistics();
    CAPTURE(statistics.drawn_chunks, statistics.meshes,
            statistics.drawn_instances, statistics.instances);
    CHECK(statistics.drawn_chunks > 0);
    CHECK(statistics.drawn_chunks < statistics.meshes);
    CHECK(statistics.drawn_instances > 0);
    CHECK(statistics.drawn_instances < static_cast<int>(statistics.instances));
  }

  // Graphics options can be switched off
  {
    bibo::render::RenderSettings settings;
    settings.hdr = false;
    settings.bloom = false;
    settings.shadows = false;
    settings.normal_mapping = false;
    settings.transparency = false;
    settings.ground_fog = false;
    scene.GetRenderer().SetViewFrustumCullingEnabled(false);
    CHECK_FALSE(scene.GetRenderer().IsViewFrustumCullingEnabled());
    bibo::render::Renderer renderer(800, 600);
    Framebuffer framebuffer(800, 600);
    renderer.Render(scene.GetRenderer(), settings, 1.0f / 60.0f);
    settings.wireframe = true;
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    renderer.Render(scene.GetRenderer(), settings, 1.0f / 60.0f);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
    // Without culling the whole world is drawn
    bibo::world::World::Statistics statistics =
        scene.GetWorld().GetStatistics();
    CHECK(statistics.drawn_chunks == statistics.meshes);
    scene.GetRenderer().SetViewFrustumCullingEnabled(true);
  }

  // View frustum culling only skips geometries that would not cover any pixel
  {
    // Every geometry is drawn in white without depth test: the image shows all
    // covered pixels. (A shaded image is not exactly reproducible: where
    // surfaces fight for the same depth, the driver may decide differently in
    // two frames.)
    Shader silhouette_shader(AssetPath("tests/gl/silhouette.vert").string(),
                             AssetPath("tests/gl/silhouette.frag").string());
    // size of the window, the camera uses its aspect ratio
    Framebuffer framebuffer(800, 600);
    glDisable(GL_DEPTH_TEST);
    silhouette_shader.Enable();
    REQUIRE(scene.GetRenderer().IsViewFrustumCullingEnabled());
    // Looking back over the start: the stone ring far ahead on the track is
    // behind the camera
    scene.GetCamera().Rotate(glm::pi<float>(), 0.0f);

    framebuffer.Clear();
    scene.GetRenderer().RenderFromCamera(&silhouette_shader);
    const int drawn_with_culling = scene.GetRenderer().GetDrawnGeometryCount();
    const std::vector<unsigned char> with_culling = framebuffer.Pixels();

    scene.GetRenderer().SetViewFrustumCullingEnabled(false);
    framebuffer.Clear();
    scene.GetRenderer().RenderFromCamera(&silhouette_shader);
    const int drawn_without_culling =
        scene.GetRenderer().GetDrawnGeometryCount();
    const std::vector<unsigned char> without_culling = framebuffer.Pixels();

    CAPTURE(drawn_with_culling, drawn_without_culling,
            scene.GetRenderer().GetGeometryCount());
    CHECK(drawn_without_culling == scene.GetRenderer().GetGeometryCount());
    CHECK(drawn_with_culling > 0);
    CHECK(drawn_with_culling < drawn_without_culling);
    REQUIRE(with_culling.size() == without_culling.size());
    int different_pixels = 0;
    for (std::size_t i = 0; i < with_culling.size(); i += 4) {
      if (with_culling[i] != without_culling[i] && ++different_pixels <= 10) {
        WARN("Pixel " << (i / 4) % 800 << ", " << (i / 4) / 800
                      << " is only covered without culling");
      }
    }
    CHECK(different_pixels == 0);
    CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
  }
}

TEST_CASE(
    "The camera turns around the bear on the track without going into the "
    "terrain",
    "[gl][scene][camera]") {
  GlContext gl;
  AssetWorkingDirectory assets;
  Shader main_shader("Shader/main_shader.vert", "Shader/main_shader.frag");
  PhysicsWorld physics_world;
  Scene scene(&gl.Window(), &main_shader, &physics_world);
  const float frame = 1.0f / 60.0f;
  scene.Update(frame);

  bibo::input::PlayerInput input;
  SECTION("Standing at the start") {}
  SECTION("Running along the track") { input.move = glm::vec2(0.0f, 1.0f); }
  SECTION("Jumping") {
    input.move = glm::vec2(0.2f, 1.0f);
    input.jump = true;
  }

  int checked = 0;
  for (int i = 0; i < 4 * 60; ++i) {
    // Round and round, low (looking up from the ground) and high
    input.look = glm::vec2(0.04f, (i / 60) % 2 == 0 ? -0.05f : 0.05f);
    if (input.jump) {
      input.jump = (i / 20) % 2 == 0;  // presses again and again
    }
    scene.Update(frame, input);
    bibo::scene::Camera& camera = scene.GetCamera();
    glm::vec3 position = camera.GetPosition();
    bibo::physics::RayHit hit;
    // Nothing static (terrain, rocks) above the camera, so it is not below the
    // surface
    if (physics_world.CastRay(position + glm::vec3(0.0f, 100.0f, 0.0f),
                              glm::vec3(0.0f, -100.0f, 0.0f), hit, true)) {
      CAPTURE(i, position, hit.position, camera.GetPitch());
      CHECK(hit.position.y < position.y);
    }
    // And not in the middle of something
    CHECK_FALSE(physics_world.CastSphere(position, glm::vec3(0.0f, 0.01f, 0.0f),
                                         0.1f, hit, true));
    ++checked;
  }
  CHECK(checked > 60);
}

TEST_CASE(
    "The bear walks to the beaver, accepts the race and is brought to the "
    "starting line for the countdown",
    "[gl][scene][quest]") {
  using bibo::scene::RaceQuest;
  GlContext gl;
  AssetWorkingDirectory assets;
  Shader main_shader("Shader/main_shader.vert", "Shader/main_shader.frag");
  PhysicsWorld physics_world;
  Scene scene(&gl.Window(), &main_shader, &physics_world);
  const float frame = 1.0f / 60.0f;
  for (int i = 0; i < 60; ++i) {
    scene.Update(frame);
  }
  const RaceQuest& quest = scene.GetRaceQuest();
  CHECK(quest.IsOffered());
  CHECK_FALSE(quest.CanTalk());  // the bear starts a few steps away
  // The beaver is in front of the bear, a bit to the side
  glm::vec3 to_beaver = scene.GetActors().GetBeaver().GetPosition() -
                        scene.GetBear().GetPosition();
  CAPTURE(to_beaver);
  CHECK(to_beaver.z < -3.0f);
  CHECK(glm::length(glm::vec2(to_beaver.x, to_beaver.z)) < 15.0f);

  // Walks there (relative to the camera, like the player)
  bibo::input::PlayerInput input;
  for (int i = 0; i < 8 * 60 && !quest.CanTalk(); ++i) {
    glm::vec3 direction = scene.GetActors().GetBeaver().GetPosition() -
                          scene.GetBear().GetPosition();
    direction.y = 0.0f;
    direction = glm::normalize(direction);
    bibo::scene::Camera& camera = scene.GetCamera();
    input.move = 0.4f * glm::vec2(glm::dot(direction, camera.GetRight()),
                                  glm::dot(direction, camera.GetForward()));
    scene.Update(frame, input);
  }
  REQUIRE(quest.CanTalk());

  // Talks, goes through the pages and says yes
  input = bibo::input::PlayerInput();
  input.interact = input.confirm = true;
  scene.Update(frame, input);
  REQUIRE(quest.GetStage() == RaceQuest::Stage::kTalking);
  bibo::input::PlayerInput press;
  press.confirm = true;
  for (int i = 0; i < 40 * 60 && quest.GetStage() == RaceQuest::Stage::kTalking;
       ++i) {
    scene.Update(frame, i % 30 == 0 ? press : bibo::input::PlayerInput());
  }
  REQUIRE(quest.GetStage() == RaceQuest::Stage::kWalkingToStart);
  std::vector<SceneEvent> events = scene.TakeEvents();
  CHECK(std::count(events.begin(), events.end(),
                   SceneEvent(RaceQuest::Event::kBeaverSound)) >
        3);  // it chatters while its words appear
  CHECK(std::count(events.begin(), events.end(),
                   SceneEvent(RaceQuest::Event::kAccepted)) == 1);
  CHECK(scene.GetCamera().IsInShot());  // the cutscene

  // The cutscene: the bear walks up to the line by itself and turns along the
  // track (the player cannot move it)
  bibo::input::PlayerInput away;
  away.move = glm::vec2(1.0f, 0.0f);
  for (int i = 0;
       i < 15 * 60 && quest.GetStage() == RaceQuest::Stage::kWalkingToStart;
       ++i) {
    scene.Update(frame, away);
  }
  REQUIRE(quest.GetStage() == RaceQuest::Stage::kCountdown);
  CHECK(quest.GetStageTime() < 0.1f);
  glm::vec3 bear = scene.GetBear().GetPosition();
  glm::vec3 start = quest.GetStartPosition();
  CAPTURE(bear, start);
  CHECK(glm::length(glm::vec2(bear.x - start.x, bear.z - start.z)) < 1.0f);
  CHECK(glm::dot(scene.GetBear().GetDirection(), quest.GetStartDirection()) >
        0.99f);
  CHECK_FALSE(scene.GetCamera().IsInShot());

  // It stands still during the countdown, then the race starts
  for (int i = 0; i < (RaceQuest::kCountdownSeconds + 1) * 60 &&
                  quest.GetStage() == RaceQuest::Stage::kCountdown;
       ++i) {
    scene.Update(frame, away);
  }
  CHECK(glm::length(glm::vec2(scene.GetBear().GetPosition().x - bear.x,
                              scene.GetBear().GetPosition().z - bear.z)) <
        0.3f);
  REQUIRE(quest.GetStage() == RaceQuest::Stage::kRacing);
  CHECK(quest.IsPlayerInControl());

  SECTION("Restarting the game ends the race") {
    scene.Restart();
    CHECK(quest.GetStage() == RaceQuest::Stage::kIdle);
    CHECK(quest.IsOffered());
  }
}

TEST_CASE(
    "Mishka lies at the largest pool and offers fishing, no salmon jump during "
    "the race",
    "[gl][scene][quest][salmon]") {
  using bibo::scene::RaceQuest;
  using bibo::scene::SalmonQuest;
  GlContext gl;
  AssetWorkingDirectory assets;
  Shader main_shader("Shader/main_shader.vert", "Shader/main_shader.frag");
  PhysicsWorld physics_world;
  Scene scene(&gl.Window(), &main_shader, &physics_world);
  const float frame = 1.0f / 60.0f;
  const SalmonQuest& fishing = scene.GetSalmonQuest();
  const RaceQuest& race = scene.GetRaceQuest();
  const bibo::scene::WaterPool& pool =
      scene.GetActors()
          .GetSalmon()
          .GetPools()[scene.GetActors().GetMishkaPool()];
  glm::vec3 mishka = scene.GetActors().GetMishka().GetPosition();
  CHECK(glm::distance(glm::vec2(mishka.x, mishka.z),
                      glm::vec2(pool.center.x, pool.center.z)) <
        pool.radius + 8.0f);
  CHECK(fishing.IsOffered());
  CHECK(fishing.GetPoolCount() ==
        static_cast<int>(scene.GetActors().GetSalmon().GetPools().size()));

  // The bear is put on dry ground on the floor of the track next to Mishka
  const bibo::world::WorldGenerator& generator =
      scene.GetWorld().GetGenerator();
  glm::vec3 place(0.0f);
  bool found = false;
  for (int i = 0; i < 32 && !found; ++i) {
    float angle = static_cast<float>(i) * glm::two_pi<float>() / 32.0f;
    glm::vec2 point = glm::vec2(mishka.x, mishka.z) +
                      3.5f * glm::vec2(std::cos(angle), std::sin(angle));
    bibo::world::TrackPath::Nearest nearest =
        generator.GetPath().FindNearest(point);
    float height = generator.Height(point);
    if (height > generator.GetSeaLevel() + 0.3f && nearest.found &&
        std::abs(nearest.lateral) < nearest.floor_half_width - 1.0f) {
      place = glm::vec3(
          point.x, height + bibo::scene::BearCharacter::GroundOffset() + 0.05f,
          point.y);
      found = true;
    }
  }
  REQUIRE(found);
  auto put_bear = [&]() {
    scene.GetWorld().EnsureCollision(place, scene.GetCamera().GetPosition());
    scene.GetBear().GetCharacter().PlaceAt(place, mishka - place);
    for (int i = 0; i < 60; ++i) {
      scene.Update(frame);
    }
  };

  SECTION(
      "Fishing: talk, accept; the beaver does not offer the race meanwhile") {
    put_bear();
    REQUIRE(fishing.CanTalk());
    bibo::input::PlayerInput input;
    input.interact = input.confirm = true;
    scene.Update(frame, input);
    REQUIRE(fishing.GetStage() == SalmonQuest::Stage::kTalking);
    CHECK(scene.GetCamera().IsInShot());
    bibo::input::PlayerInput press;
    press.confirm = true;
    for (int i = 0;
         i < 40 * 60 && fishing.GetStage() == SalmonQuest::Stage::kTalking;
         ++i) {
      scene.Update(frame, i % 30 == 0 ? press : bibo::input::PlayerInput());
    }
    REQUIRE(fishing.GetStage() == SalmonQuest::Stage::kFishing);
    CHECK(fishing.IsActive());
    std::vector<SceneEvent> events = scene.TakeEvents();
    CHECK(std::count(events.begin(), events.end(),
                     SceneEvent(SalmonQuest::Event::kBearSound)) > 3);
    CHECK(std::count(events.begin(), events.end(),
                     SceneEvent(SalmonQuest::Event::kAccepted)) == 1);
    scene.Update(frame);
    CHECK_FALSE(race.IsOffered());
    CHECK(scene.GetScore() == 0);

    scene.Restart();
    scene.Update(frame);
    CHECK_FALSE(fishing.IsActive());
    CHECK(fishing.IsOffered());
    CHECK(race.IsOffered());
  }
  SECTION("Salmon jump at the pool, but not during the race") {
    put_bear();
    // Outside of the race it is
    bibo::physics::RayHit hit;
    glm::vec3 collider = scene.GetActors().GetMishka().GetColliderCenter();
    glm::vec3 across = glm::vec3(
        scene.GetActors().GetMishka().GetColliderRadius() + 0.5f, 0.0f, 0.0f);
    CHECK(physics_world.CastRay(collider + across, -2.0f * across, hit));
    int jumps = 0;
    for (int i = 0; i < 4 * 60; ++i) {
      scene.Update(frame);
      jumps +=
          static_cast<int>(scene.GetActors().GetSalmon().GetJumps().size());
    }
    CHECK(jumps > 0);

    // The race: accepted at the beaver (the scene moves the bear to the start),
    // then the bear is put back to the pool
    scene.Restart();
    bibo::input::PlayerInput input;
    for (int i = 0; i < 8 * 60 && !race.CanTalk(); ++i) {
      glm::vec3 direction =
          glm::normalize(scene.GetActors().GetBeaver().GetPosition() -
                         scene.GetBear().GetPosition());
      bibo::scene::Camera& camera = scene.GetCamera();
      input.move = 0.4f * glm::vec2(glm::dot(direction, camera.GetRight()),
                                    glm::dot(direction, camera.GetForward()));
      scene.Update(frame, input);
    }
    REQUIRE(race.CanTalk());
    input = bibo::input::PlayerInput();
    input.interact = input.confirm = true;
    scene.Update(frame, input);
    bibo::input::PlayerInput press;
    press.confirm = true;
    for (int i = 0; i < 60 * 60 && race.GetStage() != RaceQuest::Stage::kRacing;
         ++i) {
      scene.Update(frame, i % 30 == 0 ? press : bibo::input::PlayerInput());
    }
    REQUIRE(race.GetStage() == RaceQuest::Stage::kRacing);
    CHECK_FALSE(fishing.IsOffered());
    // Mishka is no obstacle during the race
    CHECK_FALSE(physics_world.CastRay(collider + across, -2.0f * across, hit));
    put_bear();
    for (int i = 0; i < 4 * 60 && race.GetStage() == RaceQuest::Stage::kRacing;
         ++i) {
      scene.Update(frame);
      REQUIRE(scene.GetActors().GetSalmon().GetJumps().empty());
    }
    CHECK(race.GetStage() == RaceQuest::Stage::kRacing);
  }
}

TEST_CASE(
    "Chonk at the trailhead sends the bear to the stone circle and gets a "
    "report",
    "[gl][scene][quest][stones]") {
  using bibo::scene::Raccoon;
  using bibo::scene::StonesQuest;
  GlContext gl;
  AssetWorkingDirectory assets;
  Shader main_shader("Shader/main_shader.vert", "Shader/main_shader.frag");
  PhysicsWorld physics_world;
  Scene scene(&gl.Window(), &main_shader, &physics_world);
  const float frame = 1.0f / 60.0f;
  const StonesQuest& quest = scene.GetStonesQuest();
  const bibo::world::WorldGenerator& generator =
      scene.GetWorld().GetGenerator();
  CHECK(quest.IsOffered());
  CHECK(scene.GetActors().GetChonk().GetActivity() ==
        Raccoon::Activity::kSitting);
  // Chonk sits beside the first part of a foot path, on dry land
  glm::vec3 chonk = scene.GetActors().GetChonk().GetPosition();
  CHECK(generator.GetLandmarks().PathDistance(glm::vec2(chonk.x, chonk.z)) <
        bibo::world::Landmarks::kPathHalfWidth + 4.0f);
  CHECK(chonk.y > generator.GetSeaLevel());

  // Puts the bear on the ground at a distance from a point, looking at it
  auto put_bear = [&](glm::vec3 target, float distance) {
    for (int i = 0; i < 32; ++i) {
      float angle = static_cast<float>(i) * glm::two_pi<float>() / 32.0f;
      glm::vec2 point = glm::vec2(target.x, target.z) +
                        distance * glm::vec2(std::cos(angle), std::sin(angle));
      float height = generator.Height(point);
      if (height > generator.GetSeaLevel() + 0.3f &&
          generator.GetLandmarks().PathDistance(point) < 6.0f) {
        glm::vec3 place(
            point.x,
            height + bibo::scene::BearCharacter::GroundOffset() + 0.05f,
            point.y);
        scene.GetWorld().EnsureCollision(place,
                                         scene.GetCamera().GetPosition());
        scene.GetBear().GetCharacter().PlaceAt(place, target - place);
        for (int k = 0; k < 60; ++k) {
          scene.Update(frame);
        }
        return true;
      }
    }
    return false;
  };
  bibo::input::PlayerInput press;
  press.confirm = true;
  auto talk = [&]() {
    bibo::input::PlayerInput input;
    input.interact = input.confirm = true;
    scene.Update(frame, input);
    for (int i = 0; i < 60 * 60 && !quest.IsPlayerInControl(); ++i) {
      scene.Update(frame, i % 30 == 0 ? press : bibo::input::PlayerInput());
    }
    // the other quests learn that this one is on (or over)
    scene.Update(frame);
  };

  REQUIRE(put_bear(chonk, 3.5f));
  REQUIRE(scene.GetTalkPartner() == &scene.GetActors().GetChonk());
  CHECK(quest.CanTalk());
  talk();
  REQUIRE(quest.GetStage() == StonesQuest::Stage::kExploring);
  std::vector<SceneEvent> events = scene.TakeEvents();
  CHECK(std::count(events.begin(), events.end(),
                   SceneEvent(StonesQuest::Event::kAccepted)) == 1);
  // Chonk chitters while its words appear
  CHECK(std::count(events.begin(), events.end(),
                   SceneEvent(AnimalEvent::kRaccoonChatter)) > 3);
  CHECK_FALSE(scene.GetRaceQuest().IsOffered());  // one quest at a time
  // The bear faced Chonk from close by while they talked
  glm::vec3 offset = chonk - scene.GetBear().GetPosition();
  CHECK(glm::length(glm::vec2(offset.x, offset.z)) < 4.2f);

  // At the stones: the flat stone in the middle
  glm::vec3 stones = scene.GetActors().GetStoneCircle().GetPosition();
  REQUIRE(put_bear(stones, 2.5f));
  CHECK(quest.HasArrived());
  REQUIRE(scene.GetTalkPartner() == &scene.GetActors().GetStoneCircle());
  talk();
  REQUIRE(quest.GetStage() == StonesQuest::Stage::kReturning);
  CHECK(quest.HasReport());

  // Back to Chonk with the report
  REQUIRE(put_bear(chonk, 3.5f));
  talk();
  CHECK(quest.HasCompleted());
  CHECK_FALSE(quest.IsActive());
  CHECK(quest.GetReport() == StonesQuest::Report::kTruth);
  events = scene.TakeEvents();
  CHECK(std::count(events.begin(), events.end(),
                   SceneEvent(StonesQuest::Event::kCompleted)) == 1);
  CHECK(scene.GetRaceQuest().IsOffered());

  SECTION("Restarting keeps the completed quest, Chonk is back at its place") {
    scene.Restart();
    scene.Update(frame);
    CHECK(quest.HasCompleted());
    CHECK_FALSE(quest.IsOffered());
    CHECK(scene.GetActors().GetChonk().GetPosition() == chonk);
  }
}

TEST_CASE(
    "The bear swims on the waves of the sea and leaves a wake, the pools on "
    "the track are calm",
    "[gl][scene][water]") {
  GlContext gl;
  AssetWorkingDirectory assets;
  Shader main_shader("Shader/main_shader.vert", "Shader/main_shader.frag");
  PhysicsWorld physics_world;
  Scene scene(&gl.Window(), &main_shader, &physics_world);
  const float frame = 1.0f / 60.0f;
  bibo::world::World& world = scene.GetWorld();
  const bibo::world::WorldGenerator& generator = world.GetGenerator();
  const float sea = generator.GetSeaLevel();
  using bibo::scene::BearCharacter;
  BearCharacter& character = scene.GetBear().GetCharacter();

  // The water of the track stays at the sea level as the time passes
  for (int second = 0; second < 3; ++second) {
    for (const bibo::scene::WaterPool& pool :
         scene.GetActors().GetSalmon().GetPools()) {
      REQUIRE(world.GetWaterHeight(glm::vec2(pool.center.x, pool.center.z)) ==
              sea);
    }
    for (int i = 0; i < 60; ++i) {
      scene.Update(frame);
    }
  }
  CHECK(character.GetWaterLevel() == sea);
  scene.TakeEvents();

  // Out into the open sea, on the side of the island the wind comes from
  glm::vec2 open =
      generator.GetCenter() - world.GetAtmosphere().wind_direction * 420.0f;
  CHECK(world.GetWaterMap().Swell(open) == 1.0f);
  glm::vec3 place(open.x, sea, open.y);
  world.EnsureCollision(place, scene.GetCamera().GetPosition());
  character.PlaceAt(place, glm::vec3(1.0f, 0.0f, 0.0f));
  float lowest_water = sea, highest_water = sea;
  float lowest_bear = 1e9f, highest_bear = -1e9f, deepest = 0.0f;
  bibo::input::PlayerInput swim;
  swim.move = glm::vec2(0.0f, 1.0f);
  for (int i = 0; i < 12 * 60; ++i) {
    // It swims for a while, then it floats where it is
    scene.Update(frame, i < 6 * 60 ? swim : bibo::input::PlayerInput());
    if (i < 90) {
      continue;  // it settles in the water
    }
    glm::vec3 bear = scene.GetBear().GetPosition();
    float water = world.GetWaterHeight(glm::vec2(bear.x, bear.z));
    lowest_water = std::min(lowest_water, water);
    highest_water = std::max(highest_water, water);
    lowest_bear = std::min(lowest_bear, bear.y);
    highest_bear = std::max(highest_bear, bear.y);
    CAPTURE(i, water, bear);
    REQUIRE(character.IsSwimming());
    // At the surface of the wave it is on
    REQUIRE(std::abs(character.GetWaterLevel() - water) < 0.1f);
    deepest = std::max(deepest, character.GetWaterDepth());
    REQUIRE(std::abs(character.GetWaterDepth() - BearCharacter::kFloatDepth) <
            0.2f);
    if (i == 5 * 60) {
      // Its wake: ripples behind it
      CHECK_FALSE(world.GetRipples().IsCalm());
    }
  }
  CAPTURE(lowest_water, highest_water, lowest_bear, highest_bear, deepest);
  CHECK(lowest_water < sea - 0.25f);
  CHECK(highest_water > sea + 0.25f);
  CHECK(highest_bear - lowest_bear > 0.5f);
  CHECK(scene.IsBearInWater());
  // It fell into the water once, the waves are no new splashes
  std::vector<SceneEvent> events = scene.TakeEvents();
  CHECK(std::count(events.begin(), events.end(),
                   SceneEvent(AnimalEvent::kSplash)) == 1);

  // The sea is drawn with its waves: no OpenGL errors, and it moves
  bibo::render::Renderer renderer(800, 600);
  Framebuffer framebuffer(800, 600);
  scene.GetCamera().SetView(place + glm::vec3(0.0f, 6.0f, 0.0f),
                            place + glm::vec3(-30.0f, 0.0f, -22.0f));
  framebuffer.Clear();
  renderer.Render(scene.GetRenderer(), bibo::render::RenderSettings(), frame);
  std::vector<unsigned char> before = framebuffer.Pixels();
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
  CHECK(world.GetStatistics().water_triangles > 20000);
  for (int i = 0; i < 60; ++i) {
    world.Update(frame, scene.GetCamera().GetPosition(),
                 scene.GetBear().GetPosition());
  }
  framebuffer.Clear();
  renderer.Render(scene.GetRenderer(), bibo::render::RenderSettings(), frame);
  std::vector<unsigned char> after = framebuffer.Pixels();
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
  // In the lower half of the image (the sea in front of the camera)
  int changed = 0;
  for (std::size_t i = 0; i < before.size() / 2; i += 4) {
    changed += std::abs(before[i + 2] - after[i + 2]) > 6 ? 1 : 0;
  }
  CHECK(changed > 800 * 300 / 20);
}

TEST_CASE(
    "The time of the day goes on in the game, nights are darker than days",
    "[gl][scene][daycycle]") {
  GlContext gl;
  AssetWorkingDirectory assets;
  Shader main_shader("Shader/main_shader.vert", "Shader/main_shader.frag");
  PhysicsWorld physics_world;
  Scene scene(&gl.Window(), &main_shader, &physics_world);
  using bibo::world::DayCycle;

  // Behind the main menu the time stands still
  scene.SetTimePassing(false);
  for (int i = 0; i < 60; ++i) {
    scene.Update(1.0f / 60.0f);
  }
  CHECK(scene.GetDayCycle().GetHour() == DayCycle::kMorning);
  scene.SetTimePassing(true);
  for (int i = 0; i < 60; ++i) {
    scene.Update(1.0f / 60.0f);
  }
  const float hour = scene.GetDayCycle().GetHour();
  CHECK(std::abs(hour - DayCycle::kMorning - 1.0f / DayCycle::kDaySeconds) <
        1e-3f);
  // A restart does not turn it back
  scene.Restart();
  CHECK(scene.GetDayCycle().GetHour() == hour);

  bibo::render::Renderer renderer(400, 300);
  Framebuffer framebuffer(400, 300);
  auto brightness = [&](float time) {
    scene.GetDayCycle().SetHour(time);
    // the exposure gets used to the light
    for (int i = 0; i < 90; ++i) {
      scene.Update(1.0f / 30.0f);
      framebuffer.Clear();
      renderer.Render(scene.GetRenderer(), bibo::render::RenderSettings(),
                      1.0f / 30.0f);
    }
    double sum = 0.0;
    const std::vector<unsigned char> pixels = framebuffer.Pixels();
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
      sum += (pixels[i] + pixels[i + 1] + pixels[i + 2]) / 3.0;
    }
    return sum / static_cast<double>(pixels.size() / 4);
  };
  const double day = brightness(11.0f), night = brightness(0.0f);
  CAPTURE(day, night);
  CHECK(night < 0.75 * day);
  CHECK(night > 12.0);  // the player still sees where the bear goes
  CHECK_THAT(gl.Errors(), Catch::Matchers::IsEmpty());
}

TEST_CASE("Squirrels run up the trees of the forest when the bear comes close",
          "[gl][scene][wildlife]") {
  using bibo::scene::Roamer;
  using bibo::scene::Squirrel;
  GlContext gl;
  AssetWorkingDirectory assets;
  Shader main_shader("Shader/main_shader.vert", "Shader/main_shader.frag");
  PhysicsWorld physics_world;
  Scene scene(&gl.Window(), &main_shader, &physics_world);
  const float frame = 1.0f / 60.0f;
  const bibo::world::WorldGenerator& generator =
      scene.GetWorld().GetGenerator();
  auto put_bear = [&](glm::vec3 target, float distance) {
    glm::vec2 point(target.x, target.z + distance);
    glm::vec3 place(point.x,
                    generator.Height(point) +
                        bibo::scene::BearCharacter::GroundOffset() + 0.05f,
                    point.y);
    scene.GetWorld().EnsureCollision(place, scene.GetCamera().GetPosition());
    scene.GetBear().GetCharacter().PlaceAt(place, target - place);
  };
  scene.Update(frame);
  const std::vector<Squirrel>& squirrels =
      scene.GetActors().GetWildlife().GetSquirrels();
  int chased = 0, climbed = 0;
  for (std::size_t i = 0; i < squirrels.size(); ++i) {
    const Squirrel& squirrel = squirrels[i];
    if (!squirrel.IsVisible()) {
      continue;
    }
    // From out of its sight, then right next to it
    put_bear(squirrel.GetPosition(), 14.0f);
    for (int k = 0; k < 30; ++k) {
      scene.Update(frame);
    }
    put_bear(squirrel.GetPosition(), 3.5f);
    ++chased;
    bool up = false;
    for (int k = 0; k < 4 * 60; ++k) {
      scene.Update(frame);
      if (squirrel.GetActivity() == Roamer::Activity::kClimbing &&
          squirrel.GetActivityTime() > 1.0f) {
        // On the bark of something that stands there
        up = true;
        glm::vec3 inwards =
            squirrel.GetPose()[0] * glm::vec4(0.0f, -1.0f, 0.0f, 0.0f);
        bibo::physics::RayHit hit;
        glm::vec3 position = squirrel.GetPosition();
        inwards = glm::normalize(glm::vec3(inwards.x, 0.0f, inwards.z));
        REQUIRE(physics_world.CastRay(position - 0.4f * inwards, 0.8f * inwards,
                                      hit, true));
        REQUIRE(glm::distance(hit.position, position) < 0.15f);
        REQUIRE(position.y >
                generator.Height(glm::vec2(position.x, position.z)) + 1.0f);
      }
    }
    climbed += up ? 1 : 0;
  }
  CAPTURE(chased, climbed);
  CHECK(chased > 0);
  CHECK(climbed > 0);
}

TEST_CASE("A new game begins in the den and ends on the beach",
          "[gl][scene][opening]") {
  using bibo::scene::BearCharacter;
  using bibo::scene::BearRig;
  using bibo::scene::OpeningQuest;
  using bibo::scene::SceneStart;
  using Stage = OpeningQuest::Stage;
  GlContext gl;
  AssetWorkingDirectory assets;
  Shader main_shader("Shader/main_shader.vert", "Shader/main_shader.frag");
  PhysicsWorld physics_world;
  SceneStart start;
  start.kind = SceneStart::Kind::kOpening;
  Scene scene(&gl.Window(), &main_shader, &physics_world, start);
  const OpeningQuest& quest = scene.GetOpeningQuest();
  const auto& cast = scene.GetActors().GetOpeningCast();
  const auto& places = cast.GetStage();
  const float frame = 1.0f / 30.0f;

  auto ground = [&scene](glm::vec2 point) {
    return glm::vec3(point.x, scene.GetWorld().GetGenerator().Height(point),
                     point.y);
  };
  auto bear = [&scene] {
    const glm::vec3 position = scene.GetBear().GetPosition();
    return glm::vec2(position.x, position.z);
  };
  auto put_bear = [&](glm::vec2 point, glm::vec2 direction) {
    const glm::vec3 place =
        ground(point) +
        glm::vec3(0.0f, BearCharacter::GroundOffset() + 0.05f, 0.0f);
    scene.GetWorld().EnsureCollision(place, scene.GetCamera().GetPosition());
    scene.GetBear().GetCharacter().PlaceAt(
        place, glm::vec3(direction.x, 0.0f, direction.y));
  };
  // Goes on in the conversations and moves the bear on the ground plane
  auto play_until = [&](Stage stage, float seconds, glm::vec2 to) {
    for (int i = 0; static_cast<float>(i) * frame < seconds; ++i) {
      if (quest.GetStage() == stage) {
        return true;
      }
      bibo::input::PlayerInput player;
      player.confirm = i % 6 == 0;
      const glm::vec3 ahead = scene.GetCamera().GetForward();
      const glm::vec3 right = scene.GetCamera().GetRight();
      const glm::vec3 way(to.x, 0.0f, to.y);
      player.move = glm::vec2(glm::dot(way, right), glm::dot(way, ahead));
      scene.Update(frame, player);
    }
    return quest.GetStage() == stage;
  };
  const glm::vec2 nowhere(0.0f);

  // Behind the main menu the bear sleeps in its den, before dawn
  scene.SetPlaying(false);
  for (int i = 0; i < 60; ++i) {
    scene.Update(frame);
  }
  CHECK(quest.GetStage() == Stage::kSleeping);
  CHECK(scene.GetBear().GetCharacter().GetRig().GetIdle() ==
        BearRig::kIdleSleep);
  CHECK(glm::distance(bear(), places.den) < 2.0f);
  CHECK(scene.GetDayCycle().GetHour() < 6.0f);
  CHECK(scene.GetRestPlace().kind == SceneStart::Kind::kOpening);
  // The camera is close to it and sees it
  const glm::vec3 eye = scene.GetCamera().GetPosition();
  CHECK(glm::distance(eye, scene.GetBear().GetPosition()) < 7.0f);

  // The game begins right there
  scene.SetPlaying(true);
  REQUIRE(play_until(Stage::kFollowing, 60.0f, nowhere));
  CHECK(glm::distance(bear(), places.den) < 2.0f);
  put_bear(places.lookout, places.to_sea);
  REQUIRE(play_until(Stage::kSunrise, 2.0f, nowhere));
  REQUIRE(play_until(Stage::kDescending, 20.0f, nowhere));
  // In front of the nose of the whale
  put_bear(places.bay - 5.5f * places.to_sea, places.to_sea);
  REQUIRE(play_until(Stage::kPushing, 30.0f, nowhere));
  const glm::vec3 nose = cast.GetWhale().GetNose();
  REQUIRE(play_until(Stage::kRescued, 60.0f, places.to_sea));
  CHECK(glm::dot(cast.GetWhale().GetNose() - nose,
                 glm::vec3(places.to_sea.x, 0.0f, places.to_sea.y)) > 5.0f);
  REQUIRE(play_until(Stage::kIdle, 60.0f, nowhere));
  CHECK(quest.HasCompleted());
  scene.Update(frame);

  // From now on the game goes on where the bear is
  const SceneStart rest = scene.GetRestPlace();
  REQUIRE(rest.kind == SceneStart::Kind::kPlace);
  CHECK(glm::distance(rest.position, places.bay) < 12.0f);
  CHECK(ground(rest.position).y >
        scene.GetWorld().GetGenerator().GetSeaLevel());

  // Back in the main menu it lies on the beach, nobody wakes it up again
  scene.Restart();
  scene.SetPlaying(false);
  for (int i = 0; i < 90; ++i) {
    scene.Update(frame);
  }
  CHECK_FALSE(quest.IsActive());
  CHECK_FALSE(cast.GetWhale().IsVisible());
  CHECK(scene.GetBear().GetCharacter().GetRig().GetIdle() == BearRig::kIdleLie);
  CHECK(glm::distance(bear(), rest.position) <
        bibo::scene::rest::kSearchRadius + 1.0f);
}

TEST_CASE("A saved game goes on at its place and time of the day",
          "[gl][scene][opening]") {
  using bibo::scene::SceneStart;
  GlContext gl;
  AssetWorkingDirectory assets;
  Shader main_shader("Shader/main_shader.vert", "Shader/main_shader.frag");
  PhysicsWorld physics_world;
  const bibo::world::WorldGenerator& generator =
      bibo::test::SharedWorldGenerator();
  const bibo::world::PointOfInterest* bay =
      generator.GetLandmarks().Find(bibo::world::PointOfInterest::Kind::kBay);
  REQUIRE(bay);
  SceneStart start;
  start.kind = SceneStart::Kind::kPlace;
  start.position = glm::vec2(bay->position.x, bay->position.z);
  start.direction = glm::vec2(1.0f, 0.0f);
  start.hour = 17.5f;
  Scene scene(&gl.Window(), &main_shader, &physics_world, start);
  scene.SetPlaying(false);
  for (int i = 0; i < 30; ++i) {
    scene.Update(1.0f / 30.0f);
  }
  CHECK(scene.GetOpeningQuest().HasCompleted());
  CHECK_FALSE(scene.GetOpeningQuest().IsActive());
  // The time stands still behind the menu
  CHECK(std::abs(scene.GetDayCycle().GetHour() - start.hour) < 1e-3f);
  const glm::vec3 bear = scene.GetBear().GetPosition();
  CHECK(glm::distance(glm::vec2(bear.x, bear.z), start.position) <
        bibo::scene::rest::kSearchRadius + 1.0f);
  // What was saved is still saved when the player quits at once
  const SceneStart rest = scene.GetRestPlace();
  CHECK(rest.kind == SceneStart::Kind::kPlace);
  CHECK(glm::distance(rest.position, start.position) < 1e-3f);
}
