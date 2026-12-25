#include <GL/glew.h>

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_container_properties.hpp>
#include <vector>

#include "Physics/Physics.hpp"
#include "Render/Renderer.hpp"
#include "Scene/Adventure.hpp"
#include "Scene/Scene.hpp"
#include "TestSupport.hpp"
#include "Util/SaveFile.hpp"

using bibo::SaveFile;
using bibo::Shader;
using bibo::input::PlayerInput;
using bibo::physics::PhysicsWorld;
using bibo::scene::Adventure;
using bibo::scene::BearCharacter;
using bibo::scene::Encounters;
using bibo::scene::Happening;
using bibo::scene::RaceQuest;
using bibo::scene::Scene;
using bibo::scene::SceneEvent;
using bibo::scene::Statistic;
using bibo::test::AssetWorkingDirectory;
using bibo::test::GlContext;
using glm::vec3;

namespace {
const float kFrame = 1.0f / 60.0f;

/**
 * The game without its menus
 */
struct Game {
  GlContext gl;
  AssetWorkingDirectory assets;
  Shader shader{"Shader/main_shader.vert", "Shader/main_shader.frag"};
  PhysicsWorld physics;
  Scene scene{&gl.Window(), &shader, &physics};

  Adventure& Found() { return scene.GetAdventure(); }
  BearCharacter& Bear() { return scene.GetBear().GetCharacter(); }
  void Run(float seconds, const PlayerInput& input = {}) {
    for (float time = 0.0f; time < seconds - 1e-4f; time += kFrame) {
      scene.Update(kFrame, input);
    }
  }
  void Put(vec3 position, vec3 direction) {
    scene.GetWorld().EnsureCollision(position, position);
    Bear().PlaceAt(position, direction);
    scene.GetCamera().Recenter();
  }
};
}  // namespace

TEST_CASE("What the bear finds is counted, saved and survives a restart",
          "[gl][scene][adventure]") {
  Game game;
  game.Run(0.5f);
  Adventure& found = game.Found();
  REQUIRE(found.GetHoneycombs().GetCollectedCount() == 0);
  found.TakeUnsaved();

  game.Put(found.GetHoneycombs().GetSpot(0), vec3(0.0f, 0.0f, 1.0f));
  game.Run(0.2f);
  REQUIRE(found.GetHoneycombs().GetCollectedCount() == 1);
  CHECK(found.GetPop().text == "Honeycomb 1/30");
  CHECK(found.GetPop().time_left > 0.0f);
  REQUIRE(found.GetNotice() != nullptr);
  CHECK(found.GetAchievements().Get(Statistic::kHoneycombs) == 1.0f);
  CHECK(found.TakeUnsaved());
  CHECK_FALSE(found.TakeUnsaved());
  const std::vector<SceneEvent> events = game.scene.TakeEvents();
  auto heard = [&events](Happening::Type type) {
    return std::ranges::any_of(events, [type](const SceneEvent& event) {
      const Happening* happening = std::get_if<Happening>(&event);
      return happening && happening->type == type;
    });
  };
  CHECK(heard(Happening::Type::kHoneycomb));
  CHECK(heard(Happening::Type::kAchievement));  // "Sweet tooth"

  // The run begins again
  game.scene.Restart();
  CHECK(found.GetHoneycombs().GetCollectedCount() == 1);

  // The program is started again
  SaveFile file;
  found.Save(file);
  const int unlocked = found.GetAchievements().GetUnlockedCount();
  Adventure again(game.scene.GetWorld(), game.physics);
  again.Load(file);
  CHECK(again.GetHoneycombs().GetCollectedCount() == 1);
  CHECK(again.GetAchievements().GetUnlockedCount() == unlocked);
  CHECK(again.GetAchievements().Get(Statistic::kHoneycombs) == 1.0f);
  // Without telling about it a second time
  again.Update(kFrame, {}, game.Bear(), {});
  for (const Happening& happening : again.TakeHappenings()) {
    CHECK(happening.type != Happening::Type::kAchievement);
  }
}

TEST_CASE("Behind the main menu nothing is found and nothing happens by chance",
          "[gl][scene][adventure]") {
  Game game;
  Adventure& found = game.Found();
  found.SetPlaying(false);
  game.Run(Encounters::kFirst + 10.0f);
  CHECK(found.GetEncounters().GetKind() == Encounters::Kind::kNone);
  game.Put(found.GetHoneycombs().GetSpot(0), vec3(0.0f, 0.0f, 1.0f));
  game.Run(0.2f);
  CHECK(found.GetHoneycombs().GetCollectedCount() == 0);
  CHECK(found.GetAchievements().GetUnlockedCount() == 0);
  CHECK(found.GetNotice() == nullptr);

  // The time until the first encounter begins with the game
  game.scene.Restart();
  found.SetPlaying(true);
  game.Run(Encounters::kFirst - 1.0f);
  CHECK(found.GetEncounters().GetKind() == Encounters::Kind::kNone);
  game.Run(10.0f);
  CHECK(found.GetEncounters().GetKind() != Encounters::Kind::kNone);
}

TEST_CASE("The bear climbs out of the water onto the ice floes",
          "[gl][scene][adventure]") {
  Game game;
  for (const auto& floe : game.Found().GetSea().GetFloes()) {
    const vec3 to_coast(floe.to_coast.x, 0.0f, floe.to_coast.y);
    CAPTURE(floe.center, floe.radius);
    game.Put(floe.center + to_coast * (floe.radius + 4.0f), -to_coast);
    game.Run(0.5f);
    REQUIRE(game.Bear().IsSwimming());
    PlayerInput forward;
    forward.move = glm::vec2(0.0f, 1.0f);
    for (int i = 0; i < 8 * 60 && game.Bear().IsSwimming(); ++i) {
      game.scene.Update(kFrame, forward);
    }
    game.Run(0.4f, forward);
    game.Run(0.5f);
    CHECK_FALSE(game.Bear().IsSwimming());
    CHECK(glm::distance(game.Bear().GetPosition(), floe.center) <
          floe.radius + 1.0f);
  }
}

TEST_CASE("The chest makes the bear swim faster, a star makes it run faster",
          "[gl][scene][adventure]") {
  Game game;
  game.Run(0.2f);
  Adventure& found = game.Found();
  const float swimming = found.GetAbilities().swimming;
  SaveFile file;
  file.Set("letters", "11111");
  found.Load(file);
  REQUIRE(found.GetSea().IsChestKnown());
  game.Put(found.GetSea().GetChestPosition() + vec3(0.0f, 2.8f, 0.0f),
           vec3(1.0f, 0.0f, 0.0f));
  game.Run(0.5f);
  CHECK(found.GetSea().IsChestOpened());
  CHECK(found.GetAbilities().swimming > 1.2f * swimming);

  // Back on the island
  game.scene.Restart();
  game.Run(0.5f);
  const float running = found.GetAbilities().running;
  Encounters::Situation situation;
  situation.bear = game.Bear().GetPosition();
  situation.heading = game.scene.GetCamera().GetForward();
  std::vector<Happening> happenings;
  bool started = false;
  for (int i = 0; i < 30 && !started; ++i) {
    started = found.GetEncounters().Start(Encounters::Kind::kStar, situation,
                                          happenings);
  }
  REQUIRE(started);
  game.Run(Encounters::kStarFall + 0.2f);
  REQUIRE(found.GetGoal().has_value());
  CHECK(found.GetGoal()->time_left > 50.0f);
  game.Put(found.GetEncounters().GetPosition(), vec3(1.0f, 0.0f, 0.0f));
  game.Run(0.2f);
  CHECK(found.GetAbilities().running > running);
  CHECK(found.GetAchievements().Get(Statistic::kStars) == 1.0f);
  game.Run(Adventure::kStarPower + 0.5f);
  CHECK(found.GetAbilities().running == running);
}

TEST_CASE("The quests are celebrated and counted", "[gl][scene][adventure]") {
  Game game;
  game.Run(0.2f);
  Adventure& found = game.Found();
  Adventure::Situation situation;
  situation.checkpoint = 3;
  situation.checkpoint_count = 8;
  situation.race_time = 80.0f;
  auto tell = [&](SceneEvent event) {
    const std::vector<SceneEvent> events{event};
    found.Update(kFrame, situation, game.Bear(), events);
  };
  tell(RaceQuest::Event::kCheckpoint);
  CHECK(found.GetPop().text == "Checkpoint 3/8");
  const std::size_t before = found.GetEffects().GetParticles().size();
  tell(RaceQuest::Event::kCompleted);
  CHECK(found.GetEffects().GetParticles().size() > before + 100);  // confetti
  CHECK(found.GetAchievements().Get(Statistic::kRacesWon) == 1.0f);
  CHECK(found.GetAchievements().Get(Statistic::kFastRaces) == 1.0f);
  situation.race_time = 200.0f;
  tell(RaceQuest::Event::kCompleted);
  CHECK(found.GetAchievements().Get(Statistic::kRacesWon) == 2.0f);
  CHECK(found.GetAchievements().Get(Statistic::kFastRaces) == 1.0f);

  // Every shape is drawn without an error of OpenGL
  bibo::render::Renderer renderer(320, 240);
  renderer.Render(game.scene.GetRenderer(), bibo::render::RenderSettings(),
                  kFrame);
  CHECK_THAT(game.gl.Errors(), Catch::Matchers::IsEmpty());
}
