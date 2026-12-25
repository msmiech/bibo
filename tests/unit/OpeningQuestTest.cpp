#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <functional>
#include <glm/glm.hpp>
#include <string>
#include <utility>
#include <vector>

#include "Scene/OpeningCast.hpp"
#include "Scene/OpeningQuest.hpp"
#include "Scene/RestSpot.hpp"
#include "Scene/SceneStart.hpp"
#include "Scene/TrailGuide.hpp"
#include "Scene/Whale.hpp"
#include "Util/SaveFile.hpp"

using bibo::scene::OpeningCast;
using bibo::scene::OpeningQuest;
using bibo::scene::Raccoon;
using bibo::scene::SceneStart;
using bibo::scene::TrailGuide;
using bibo::scene::Whale;

using glm::vec2;
using glm::vec3;

using Event = OpeningQuest::Event;
using Stage = OpeningQuest::Stage;
namespace rest = bibo::scene::rest;

namespace {
const float kFrame = 1.0f / 30.0f;

/**
 * The quest and what the bear and the others do
 */
struct Morning {
  OpeningQuest quest;
  OpeningQuest::Situation situation;
  std::vector<Event> events;

  Morning() {
    quest.Begin();
    situation.guides_here = true;
  }

  void Update(float seconds = kFrame) {
    for (float time = 0.0f; time < seconds - 0.5f * kFrame; time += kFrame) {
      quest.Update(kFrame, situation);
      situation.dialog = {};
      for (const Event event : quest.TakeEvents()) {
        events.push_back(event);
      }
    }
  }

  /**
   * Presses the button until the stage is over
   */
  void Talk() {
    const Stage stage = quest.GetStage();
    for (int i = 0; i < 200 && quest.GetStage() == stage; ++i) {
      situation.dialog.confirm = i % 5 == 4;
      Update();
    }
    REQUIRE(quest.GetStage() != stage);
  }

  /**
   * Everything until the bear is in the stage
   */
  void PlayUntil(Stage stage) {
    auto reached = [&] { return quest.GetStage() == stage; };
    Update();
    Talk();
    if (reached()) return;  // kFollowing
    situation.at_lookout = true;
    situation.trail_progress = 1.0f;
    Update();
    if (reached()) return;  // kSunrise
    situation.at_lookout = false;
    Update(OpeningQuest::kSunriseTime + 0.1f);
    situation.trail_progress = 0.0f;
    if (reached()) return;  // kDescending
    situation.at_bay = true;
    Update();
    if (reached()) return;  // kMeeting
    Talk();
    if (reached()) return;  // kPushing
    situation.whale_progress = 1.0f;
    Update();
    if (reached()) return;  // kRescued
    situation.whale_gone = true;
    Update();
    if (reached()) return;  // kFarewell
    Talk();
  }

  bool Happened(Event event) const {
    return std::find(events.begin(), events.end(), event) != events.end();
  }
};

/**
 * A beach: the land is where x < 0, the ground falls towards the sea. The water
 * is at the height 0.
 */
float Beach(vec2 position) {
  return std::clamp(1.0f - 0.2f * position.x, -6.0f, 2.0f);
}

Whale StrandedWhale() {
  Whale whale([](vec2 position) { return Beach(position); },
              [](vec2) { return 0.0f; });
  whale.Strand(vec2(-2.0f, 0.0f), vec2(1.0f, 0.0f));
  return whale;
}

/**
 * A small island: the trail goes from the den at (-60, 0) up to the lookout at
 * (-60, 40) and down to the beach at (0, 0)
 */
struct Bay {
  OpeningCast cast;
  OpeningQuest quest;
  OpeningCast::Viewer viewer;
  bibo::scene::DialogInput button;

  static std::vector<vec3> Line(vec2 from, vec2 to) {
    std::vector<vec3> points;
    const int count = static_cast<int>(glm::distance(from, to));
    for (int i = 0; i <= count; ++i) {
      const vec2 point =
          glm::mix(from, to, static_cast<float>(i) / static_cast<float>(count));
      points.emplace_back(point.x, 2.0f, point.y);
    }
    return points;
  }

  static OpeningCast::Stage Places() {
    OpeningCast::Stage stage;
    stage.den = vec2(-60.0f, 0.0f);
    stage.den_facing = vec2(0.0f, 1.0f);
    stage.lookout = vec2(-60.0f, 40.0f);
    stage.bay = vec2(0.0f);
    stage.to_sea = vec2(1.0f, 0.0f);
    stage.trail_up = Line(stage.den, stage.lookout);
    stage.trail_down = Line(stage.lookout, stage.bay);
    return stage;
  }

  static OpeningCast::Island Ground() {
    auto dry = [](float deepest) {
      return [deepest](vec2 position, float& height) {
        height = Beach(position);
        return height > deepest;
      };
    };
    OpeningCast::Island island;
    island.raccoons = dry(-0.3f);
    island.wild = dry(0.2f);
    island.shore = dry(-0.1f);
    island.surface = [](vec2 position) {
      return std::max(Beach(position), 0.0f);
    };
    island.ground = [](vec2 position) { return Beach(position); };
    island.water = [](vec2) { return 0.0f; };
    return island;
  }

  Bay() : cast(Places(), Ground()) {
    quest.Begin();
    cast.Reset(true);
    MoveTo(vec2(-60.0f, 0.0f));
  }

  void MoveTo(vec2 position) {
    viewer.bear = vec3(position.x, Beach(position) + 0.7f, position.y);
    viewer.bear_head = viewer.bear + vec3(0.0f, 0.5f, 0.0f);
  }

  void Update() {
    OpeningQuest::Situation situation;
    cast.Describe(situation);
    situation.dialog = std::exchange(button, {});
    quest.Update(kFrame, situation);
    cast.Update(kFrame, quest, viewer);
  }

  /**
   * Talks, walks where the quest wants it and pushes until the stage is reached
   */
  bool PlayUntil(Stage stage, float seconds) {
    int frame = 0;
    for (float time = 0.0f; time < seconds; time += kFrame, ++frame) {
      if (quest.GetStage() == stage) {
        return true;
      }
      button.confirm = frame % 10 == 0 && !quest.CanSkip();
      viewer.bear_heading = vec3(0.0f);
      if (quest.IsPlayerInControl()) {
        const vec2 bear(viewer.bear.x, viewer.bear.z);
        vec2 goal = cast.GetGoal();
        if (quest.GetStage() == Stage::kPushing) {
          // To its nose, and on towards the sea
          viewer.bear_heading = vec3(1.0f, 0.0f, 0.0f);
          goal -= vec2(0.9f, 0.0f);
        }
        const float away = glm::distance(bear, goal);
        if (away > 0.05f) {
          MoveTo(bear + (goal - bear) * std::min(6.0f * kFrame / away, 1.0f));
        }
      }
      Update();
    }
    return quest.GetStage() == stage;
  }
};
}  // namespace

TEST_CASE("The opening quest tells its story from the den to the farewell",
          "[quest][opening]") {
  Morning morning;
  const OpeningQuest& quest = morning.quest;
  CHECK(quest.IsActive());
  CHECK(quest.GetStage() == Stage::kSleeping);

  SECTION("Behind the main menu the bear sleeps on") {
    morning.situation.playing = false;
    morning.Update(60.0f);
    CHECK(quest.GetStage() == Stage::kSleeping);
    CHECK(quest.IsBearAsleep());
    CHECK_FALSE(quest.IsPlayerInControl());
    CHECK(quest.GetHour() == OpeningQuest::kSleepHour);
  }
  SECTION("The raccoons wake it up when they are there") {
    morning.situation.guides_here = false;
    morning.Update(2.0f);
    CHECK(quest.GetStage() == Stage::kWaking);
    CHECK_FALSE(quest.GetDialog().IsOpen());
    morning.situation.guides_here = true;
    morning.Update();
    CHECK(quest.GetDialog().IsOpen());
    CHECK(quest.GetConversationPartner() == OpeningQuest::kPip);
    CHECK(quest.IsBearAsleep());
    morning.Talk();
    CHECK_FALSE(quest.IsBearAsleep());
    CHECK(morning.Happened(Event::kWoken));
    CHECK(quest.GetStage() == Stage::kFollowing);
    CHECK(quest.IsPlayerInControl());
    CHECK_FALSE(quest.GetObjective().empty());
  }
  SECTION("They do not wait forever for each other") {
    morning.situation.guides_here = false;
    morning.Update(OpeningQuest::kMaxWait + 0.5f);
    CHECK(quest.GetDialog().IsOpen());
  }
  SECTION("Every stage follows the last one, at the end it is completed") {
    morning.PlayUntil(Stage::kIdle);
    CHECK(quest.HasCompleted());
    CHECK_FALSE(quest.IsActive());
    CHECK(quest.IsPlayerInControl());
    CHECK(quest.GetCompletedAge() < 1.0f);
    for (const Event event :
         {Event::kWoken, Event::kSetOff, Event::kSunrise, Event::kSunriseOver,
          Event::kBayReached, Event::kPushStarted, Event::kWhaleAfloat,
          Event::kCompleted}) {
      CHECK(std::count(morning.events.begin(), morning.events.end(), event) ==
            1);
    }
  }
}

TEST_CASE("The cutscenes can be skipped, but not by accident",
          "[quest][opening]") {
  Morning morning;
  morning.PlayUntil(Stage::kSunrise);
  CHECK_FALSE(morning.quest.IsPlayerInControl());
  // Whoever still presses the button from before sees the sunrise
  morning.situation.dialog.confirm = true;
  morning.Update();
  CHECK_FALSE(morning.quest.CanSkip());
  CHECK(morning.quest.GetStage() == Stage::kSunrise);
  morning.Update(OpeningQuest::kSkipDelay);
  CHECK(morning.quest.CanSkip());
  morning.situation.dialog.confirm = true;
  morning.Update();
  CHECK(morning.quest.GetStage() == Stage::kDescending);
}

TEST_CASE("A bear that knows a short cut may miss the sunrise",
          "[quest][opening]") {
  Morning morning;
  morning.PlayUntil(Stage::kFollowing);
  morning.situation.at_bay = true;
  morning.Update();
  CHECK(morning.quest.GetStage() == Stage::kMeeting);
}

TEST_CASE("The sun rises with the story", "[quest][opening]") {
  Morning morning;
  const OpeningQuest& quest = morning.quest;
  morning.PlayUntil(Stage::kFollowing);
  // Dark and misty at the den, brighter the farther the bear goes, but the
  // sun waits below the horizon (6 o'clock) until the bear is at the lookout
  CHECK(quest.GetHour() == OpeningQuest::kSleepHour);
  CHECK(quest.GetMist() == 1.0f);
  morning.situation.trail_progress = 0.5f;
  morning.Update(10.0f);
  const float half_way = quest.GetHour();
  CHECK(half_way > OpeningQuest::kSleepHour + 0.2f);
  // The time does not go back with the bear
  morning.situation.trail_progress = 0.1f;
  morning.Update(5.0f);
  CHECK(quest.GetHour() == half_way);
  morning.situation.trail_progress = 1.0f;
  morning.Update(10.0f);
  CHECK(quest.GetHour() < 6.0f);
  CHECK(quest.GetMist() == 1.0f);

  morning.situation.at_lookout = true;
  morning.Update();
  float hour = quest.GetHour(), mist = quest.GetMist();
  while (quest.GetStage() == Stage::kSunrise) {
    morning.Update();
    // Neither the sun nor the mist jump
    REQUIRE(quest.GetHour() >= hour);
    REQUIRE(quest.GetHour() - hour < 0.01f);
    REQUIRE(std::abs(quest.GetMist() - mist) < 0.01f);
    hour = quest.GetHour();
    mist = quest.GetMist();
  }
  CHECK(quest.GetHour() > 6.3f);
  CHECK(quest.GetMist() < 0.5f);
}

TEST_CASE("Restarting begins the opening quest again until it is completed",
          "[quest][opening]") {
  Morning morning;
  morning.PlayUntil(Stage::kPushing);
  morning.quest.Abort();
  CHECK(morning.quest.GetStage() == Stage::kSleeping);
  CHECK(morning.quest.GetHour() == OpeningQuest::kSleepHour);
  CHECK(morning.quest.GetWhaleProgress() == 0.0f);

  Morning other;
  other.PlayUntil(Stage::kIdle);
  other.quest.Abort();
  CHECK_FALSE(other.quest.IsActive());
  CHECK(other.quest.HasCompleted());
  // No banner a second time
  CHECK(std::isinf(other.quest.GetCompletedAge()));

  OpeningQuest saved;
  saved.SetCompleted();
  CHECK_FALSE(saved.IsActive());
  CHECK(saved.HasCompleted());
  CHECK(std::isinf(saved.GetCompletedAge()));
}

TEST_CASE("Pip and Mo talk with their own names and marks",
          "[quest][opening]") {
  Morning morning;
  const OpeningQuest& quest = morning.quest;
  morning.PlayUntil(Stage::kFollowing);
  CHECK(quest.GetMarker(OpeningQuest::kPip) != OpeningQuest::Marker::kNone);
  CHECK(quest.GetMarker(OpeningQuest::kMo) == OpeningQuest::Marker::kNone);
  CHECK(quest.GetMarker(OpeningQuest::kWhale) == OpeningQuest::Marker::kNone);
  CHECK(quest.GetPartnerName(OpeningQuest::kMo) == OpeningQuest::kMoName);
  CHECK(morning.Happened(Event::kPipSound));
  CHECK(morning.Happened(Event::kMoSound));
  CHECK(OpeningQuest::React(Event::kMoSound).partner == OpeningQuest::kMo);
  CHECK(OpeningQuest::React(Event::kPipSound).speak);
  // The remarks on the way do not stop the bear
  morning.Update(1.0f);
  CHECK(quest.GetDialog().IsOpen());
  CHECK(quest.GetConversationPartner() == -1);
  CHECK(quest.IsPlayerInControl());
}

TEST_CASE("A trail guide knows how far the bear came", "[opening][trail]") {
  const TrailGuide empty;
  CHECK(empty.GetLength() == 0.0f);

  // 20 ahead (x), then 20 to the right (z)
  std::vector<vec3> points;
  for (int i = 0; i <= 20; ++i) {
    points.emplace_back(static_cast<float>(i), 5.0f, 0.0f);
  }
  for (int i = 1; i <= 20; ++i) {
    points.emplace_back(20.0f, 5.0f, static_cast<float>(i));
  }
  TrailGuide trail(points);
  CHECK(std::abs(trail.GetLength() - 40.0f) < 1e-3f);
  CHECK(trail.GetProgress() == 0.0f);
  CHECK(glm::distance(trail.PointAt(10.0f), vec2(10.0f, 0.0f)) < 1e-3f);
  CHECK(glm::distance(trail.PointAt(30.0f), vec2(20.0f, 10.0f)) < 1e-3f);
  // To its right side
  CHECK(glm::distance(trail.PointAt(10.0f, 2.0f), vec2(10.0f, 2.0f)) < 1e-3f);

  trail.Update(vec2(10.0f, 1.0f));
  CHECK(std::abs(trail.GetAlong() - 10.0f) < 0.6f);
  // It does not lose its way when it turns back or leaves the path
  trail.Update(vec2(4.0f, 0.0f));
  CHECK(trail.GetAlong() > 9.0f);
  trail.Update(vec2(-200.0f, 90.0f));
  CHECK(trail.GetAlong() > 9.0f);
  trail.Update(vec2(20.0f, 20.0f));
  CHECK(trail.GetProgress() > 0.98f);
  trail.Reset();
  CHECK(trail.GetProgress() == 0.0f);
}

TEST_CASE("The bear pushes the stranded whale back into the sea",
          "[opening][whale]") {
  Whale whale = StrandedWhale();
  whale.Update(kFrame, false);
  CHECK(glm::distance(vec2(whale.GetNose().x, whale.GetNose().z),
                      vec2(-2.0f, 0.0f)) < 0.5f);
  // It lies on the sand, not in it
  CHECK(whale.GetCenter().y > Beach(vec2(whale.GetCenter().x, 0.0f)));

  SECTION("Nobody pushes it: it stays, and breathes") {
    bool blew = false;
    for (int i = 0; i < 60 * 30; ++i) {
      whale.Update(kFrame, false);
      blew = blew || whale.TakeBlow();
    }
    CHECK(whale.GetProgress() == 0.0f);
    CHECK(blew);
    CHECK(whale.GetActivity() == Whale::Activity::kStranded);
  }
  SECTION("Pushed it moves with the waves, does not go back, and is afloat") {
    float time = 0.0f, last = 0.0f;
    while (whale.GetProgress() < 1.0f && time < 60.0f) {
      whale.Update(kFrame, true);
      REQUIRE(whale.GetProgress() >= last);
      last = whale.GetProgress();
      time += kFrame;
    }
    CAPTURE(time);
    CHECK(time > 6.0f);  // some work
    CHECK(time < 25.0f);
    CHECK(whale.GetActivity() == Whale::Activity::kSwimming);
    // It swims away and dives
    for (time = 0.0f; time < Whale::kFarewellTime + 1.0f; time += kFrame) {
      whale.Update(kFrame, false);
    }
    CHECK_FALSE(whale.IsVisible());
    CHECK(whale.GetProgress() == 1.0f);
  }
  SECTION("Only at its nose the bear can push it") {
    const vec3 nose = whale.GetNose();
    CHECK(whale.IsAtNose(nose - vec3(0.5f, 0.0f, 0.0f), 1.0f));
    CHECK_FALSE(whale.IsAtNose(nose - vec3(6.0f, 0.0f, 0.0f), 1.0f));
    CHECK_FALSE(
        whale.IsAtNose(whale.GetCenter() + vec3(4.0f, 0.0f, 3.0f), 1.0f));
  }
  SECTION("The bear cannot walk through it") {
    const std::vector<Whale::Sphere> body = whale.GetColliders();
    REQUIRE(body.size() > 2);
    for (const Whale::Sphere& sphere : body) {
      CHECK(sphere.radius > 0.1f);
      CHECK(glm::distance(sphere.center, whale.GetCenter()) <
            1.1f * Whale::kScale);
    }
  }
}

TEST_CASE("The raccoons lead the bear through the whole opening quest",
          "[opening][quest]") {
  Bay bay;
  const std::vector<Raccoon>& raccoons = bay.cast.GetRaccoons();
  // The animals are at the whale from the beginning
  CHECK(bay.cast.GetWhale().IsVisible());
  CHECK(raccoons[2].IsVisible());
  CHECK_FALSE(raccoons[0].IsVisible());

  REQUIRE(bay.PlayUntil(Stage::kFollowing, 40.0f));
  CHECK(raccoons[0].IsVisible());
  CHECK(raccoons[1].IsVisible());

  // They wait when the bear waits, and run ahead of it
  for (int i = 0; i < 90; ++i) {
    bay.Update();
  }
  const float ahead = raccoons[0].GetPosition().z;
  CHECK(ahead > 4.0f);
  CHECK(ahead < 12.0f);
  REQUIRE(bay.PlayUntil(Stage::kSunrise, 40.0f));
  REQUIRE(bay.PlayUntil(Stage::kDescending, 30.0f));
  REQUIRE(bay.PlayUntil(Stage::kPushing, 60.0f));

  // Without the bear nothing moves
  bay.viewer.bear_heading = vec3(0.0f);
  for (int i = 0; i < 90; ++i) {
    bay.Update();
  }
  CHECK(bay.cast.GetWhale().GetProgress() == 0.0f);

  REQUIRE(bay.PlayUntil(Stage::kRescued, 60.0f));
  // Everybody who watches it has a place of their own
  for (int i = 0; i < 90; ++i) {
    bay.Update();
  }
  for (std::size_t i = 0; i < raccoons.size(); ++i) {
    for (std::size_t k = i + 1; k < raccoons.size(); ++k) {
      CAPTURE(i, k);
      CHECK(glm::distance(raccoons[i].GetPosition(),
                          raccoons[k].GetPosition()) > 1.0f);
    }
  }
  REQUIRE(bay.PlayUntil(Stage::kIdle, 60.0f));

  // They go home, and are gone when nobody sees them
  bay.viewer.sees = [](vec3) { return false; };
  for (int i = 0; i < 10 * 30; ++i) {
    bay.Update();
  }
  for (const Raccoon& raccoon : raccoons) {
    CHECK_FALSE(raccoon.IsVisible());
  }
  CHECK_FALSE(bay.cast.GetSquirrels()[0].IsVisible());
  CHECK_FALSE(bay.cast.GetWhale().IsVisible());
}

TEST_CASE("Nobody is there when the opening quest is not played",
          "[opening][quest]") {
  Bay bay;
  bay.quest.SetCompleted();
  bay.cast.Reset(false);
  bay.Update();
  for (const Raccoon& raccoon : bay.cast.GetRaccoons()) {
    CHECK_FALSE(raccoon.IsVisible());
  }
  CHECK_FALSE(bay.cast.GetWhale().IsVisible());
  CHECK_FALSE(bay.cast.GetBadgers()[0].IsVisible());
}

TEST_CASE("A raccoon at the water turns around and walks back",
          "[opening][raccoon]") {
  // It stands at the edge of the water (x = 0) and looks at the sea
  Raccoon raccoon(
      [](vec2 position, float& height) {
        height = 0.0f;
        return position.x < 0.0f;
      },
      7u);
  raccoon.AppearAt(vec2(-0.02f, 0.0f), vec2(10.0f, 0.0f));
  const vec3 sea(10.0f, 0.5f, 0.0f);
  raccoon.GoTo(vec2(5.0f, 0.0f), 3.0f);
  for (int i = 0; i < 60; ++i) {
    raccoon.Update(kFrame, sea);
  }
  CHECK(raccoon.GetActivity() == Raccoon::Activity::kWaiting);
  CHECK(raccoon.GetPosition().x < 0.0f);
  // Back and to the side: it still looks at the water when it begins to turn
  raccoon.GoTo(vec2(-3.0f, 4.0f), 3.0f);
  for (int i = 0; i < 5 * 30; ++i) {
    raccoon.Update(kFrame, sea);
  }
  CHECK(glm::distance(vec2(raccoon.GetPosition().x, raccoon.GetPosition().z),
                      vec2(-3.0f, 4.0f)) < 0.5f);
}

TEST_CASE("The game goes on where it was saved", "[opening][save]") {
  bibo::SaveFile file;
  // Nothing saved: the opening quest
  CHECK(SceneStart::Load(file).kind == SceneStart::Kind::kOpening);

  // It is not completed: there is no place yet
  SceneStart start;
  start.kind = SceneStart::Kind::kOpening;
  start.Save(file);
  CHECK(SceneStart::Load(file).kind == SceneStart::Kind::kOpening);

  start.kind = SceneStart::Kind::kPlace;
  start.position = vec2(-12.5f, 230.25f);
  start.direction = vec2(-0.6f, 0.8f);
  start.hour = 17.5f;
  start.Save(file);
  const SceneStart loaded = SceneStart::Load(file);
  REQUIRE(loaded.kind == SceneStart::Kind::kPlace);
  CHECK(glm::distance(loaded.position, start.position) < 1e-3f);
  CHECK(glm::distance(loaded.direction, start.direction) < 1e-3f);
  CHECK(std::abs(loaded.hour - start.hour) < 1e-3f);

  // Somebody edited the file
  for (const char* broken : {"", "bear", "1 2", "1 2 0 0 5", "nan 2 0 1 5",
                             "1 2 0 1 -3", "1 2 0 1"}) {
    CAPTURE(broken);
    file.Set("place", broken);
    CHECK(SceneStart::Load(file).kind == SceneStart::Kind::kOpening);
  }
}

TEST_CASE("The bear rests where the camera of the main menu sees it",
          "[opening][rest]") {
  const rest::Spot saved{vec2(10.0f, 20.0f), vec2(0.0f, 1.0f)};
  auto flat = [](vec2, float& height) {
    height = 1.0f;
    return true;
  };
  auto clear = [](const rest::Spot& spot, const rest::Obstacle& tree) {
    for (float swing = -rest::kViewSwing; swing <= rest::kViewSwing;
         swing += 0.1f) {
      const vec2 to_eye =
          rest::ToCamera(spot.direction, rest::kViewAngle + swing);
      for (float away = 0.0f; away <= rest::kViewDistance; away += 0.25f) {
        if (glm::distance(spot.position + to_eye * away, tree.position) <
            tree.radius) {
          return false;
        }
      }
    }
    return true;
  };

  SECTION("Nothing is in the way: exactly there") {
    const rest::Spot spot = rest::Find(saved, {}, flat);
    CHECK(glm::distance(spot.position, saved.position) < 1e-3f);
    CHECK(glm::distance(spot.direction, saved.direction) < 1e-3f);
  }
  SECTION("A tree in front of it: it turns around") {
    const rest::Obstacle tree{
        saved.position +
            3.5f * rest::ToCamera(saved.direction, rest::kViewAngle),
        2.0f};
    CHECK_FALSE(clear(saved, tree));
    const rest::Spot spot = rest::Find(saved, {tree}, flat);
    CHECK(glm::distance(spot.position, saved.position) < 1e-3f);
    CHECK(clear(spot, tree));
  }
  SECTION("Below a tree: it lies down next to it") {
    const rest::Obstacle tree{saved.position + vec2(0.5f, 0.0f), 3.5f};
    const rest::Spot spot = rest::Find(saved, {tree}, flat);
    CHECK(clear(spot, tree));
    CHECK(glm::distance(spot.position, saved.position) <=
          rest::kSearchRadius + 0.01f);
  }
  SECTION("Not in the sea, and not in front of a wall") {
    const rest::Obstacle tree{saved.position, 3.0f};
    auto coast = [](vec2 position, float& height) {
      height = position.x > 10.0f ? -1.0f : position.y < 18.0f ? 9.0f : 1.0f;
      return height > 0.0f;
    };
    const rest::Spot spot = rest::Find(saved, {tree}, coast);
    CHECK(spot.position.x <= 10.0f);
    const vec2 eye =
        spot.position +
        rest::ToCamera(spot.direction, rest::kViewAngle) * rest::kViewDistance;
    CHECK(eye.y >= 18.0f);
  }
}
