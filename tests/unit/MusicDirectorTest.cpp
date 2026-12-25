#include <catch2/catch_test_macros.hpp>

#include "Audio/MusicDirector.hpp"

using bibo::audio::MusicDirector;
using bibo::audio::MusicSituation;
using bibo::audio::Track;

namespace {
const float kStep = 1.0f / 60.0f;

/**
 * @return How often the track changed
 */
int Run(MusicDirector& director, const MusicSituation& situation,
        float seconds) {
  int changes = 0;
  for (float time = 0.0f; time < seconds; time += kStep) {
    Track before = director.GetTrack();
    director.Update(kStep, situation);
    changes += director.GetTrack() != before ? 1 : 0;
  }
  return changes;
}
}  // namespace

TEST_CASE("Every state of the game has its music", "[audio][rules]") {
  MusicDirector director;
  CHECK(director.GetTrack() == Track::kMenu);  // while the game loads
  Run(director, {.main_menu = true}, 1.0f);
  CHECK(director.GetTrack() == Track::kMenu);

  // The game begins with the music of the menu, until the sun rises
  CHECK(Run(director, {.dawn = true}, 20.0f) == 0);

  // The menu and the quests change the music at once
  director.Update(kStep, {});
  CHECK(director.GetTrack() == Track::kIsland);
  director.Update(kStep, {.racing = true});
  CHECK(director.GetTrack() == Track::kRace);
  director.Update(kStep, {});
  CHECK(director.GetTrack() == Track::kIsland);
  director.Update(kStep, {.fishing = true});
  CHECK(director.GetTrack() == Track::kWater);
  director.Update(kStep, {.main_menu = true});
  CHECK(director.GetTrack() == Track::kMenu);
}

TEST_CASE("A quest keeps its music wherever the bear goes", "[audio][rules]") {
  MusicDirector director;
  Run(director, {}, 20.0f);
  CHECK(Run(director, {.racing = true, .in_water = true}, 20.0f) == 1);
  CHECK(director.GetTrack() == Track::kRace);
  // The race was lost in the water
  director.Update(kStep, {.in_water = true});
  CHECK(director.GetTrack() == Track::kWater);

  Run(director, {.fishing = true, .stones_distance = 1.0f}, 20.0f);
  CHECK(director.GetTrack() == Track::kWater);
}

TEST_CASE("The music of a place waits until the bear stays there",
          "[audio][rules]") {
  MusicDirector director;
  Run(director, {}, 20.0f);
  const MusicSituation water{.in_water = true};

  SECTION("A jump into a puddle changes nothing") {
    CHECK(Run(director, water, 0.8f * MusicDirector::kEnterTime) == 0);
    CHECK(Run(director, {}, 20.0f) == 0);
    CHECK(director.GetTrack() == Track::kIsland);
  }
  SECTION("Swimming does") {
    CHECK(Run(director, water, 2.0f * MusicDirector::kEnterTime) == 1);
    CHECK(director.GetTrack() == Track::kWater);
    // A moment on a rock is not the end of it
    Run(director, water, 20.0f);
    CHECK(Run(director, {}, 0.8f * MusicDirector::kLeaveTime) == 0);
    Run(director, water, 1.0f);
    CHECK(director.GetTrack() == Track::kWater);
    CHECK(Run(director, {}, 2.0f * MusicDirector::kLeaveTime) == 1);
    CHECK(director.GetTrack() == Track::kIsland);
  }
  SECTION("Playing at the edge of the water for a minute hardly does") {
    for (float period : {0.1f, 1.0f, 3.0f, 6.0f}) {
      CAPTURE(period);
      int changes = 0;
      for (float time = 0.0f; time < 60.0f; time += 2.0f * period) {
        changes += Run(director, water, period);
        changes += Run(director, {}, period);
      }
      CHECK(static_cast<float>(changes) <= 60.0f / MusicDirector::kMinTime);
    }
  }
}

TEST_CASE("The stones have their music around them", "[audio][rules]") {
  MusicDirector director;
  Run(director, {}, 20.0f);
  auto at = [](float distance) {
    return MusicSituation{.stones_distance = distance};
  };
  const float between =
      0.5f * (MusicDirector::kStonesNear + MusicDirector::kStonesFar);
  CHECK(Run(director, at(between), 20.0f) == 0);
  CHECK(Run(director, at(MusicDirector::kStonesNear - 1.0f), 5.0f) == 1);
  CHECK(director.GetTrack() == Track::kStones);
  // Walking up and down where it began does not switch it
  for (int i = 0; i < 5; ++i) {
    CHECK(Run(director, at(between), 6.0f) == 0);
    CHECK(Run(director, at(MusicDirector::kStonesNear - 1.0f), 6.0f) == 0);
  }
  CHECK(Run(director, at(MusicDirector::kStonesFar + 1.0f), 10.0f) == 1);
  CHECK(director.GetTrack() == Track::kIsland);
}

TEST_CASE("The music is quieter in the pause and while somebody talks",
          "[audio][rules]") {
  MusicDirector director;
  Run(director, {}, 20.0f);
  CHECK(director.GetLevel() == 1.0f);
  director.Update(kStep, {.talking = true});
  CHECK(director.GetLevel() == MusicDirector::kTalkingLevel);
  // The pause stops the game, also what the music waits for
  CHECK(Run(director, {.paused = true, .in_water = true}, 20.0f) == 0);
  CHECK(director.GetLevel() == MusicDirector::kPausedLevel);
  director.Update(kStep, {});
  CHECK(director.GetLevel() == 1.0f);
  CHECK(director.GetTrack() == Track::kIsland);
}
