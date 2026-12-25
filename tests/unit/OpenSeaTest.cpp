#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <set>
#include <string>
#include <vector>

#include "Scene/OpenSea.hpp"

using bibo::scene::Effects;
using bibo::scene::Happening;
using bibo::scene::OpenSea;
using glm::vec2;
using glm::vec3;
using Type = Happening::Type;

namespace places = bibo::scene::places;

namespace {
const float kFrame = 1.0f / 60.0f;

/**
 * An endless calm sea (10 m deep where x > 0, land elsewhere) with the floes in
 * a row far out
 */
struct Coast {
  OpenSea sea;
  Effects effects;
  std::vector<Happening> happenings;
  OpenSea::Situation bear;

  Coast()
      : sea(MakeFloes(),
            {.surface = [](vec2) { return 0.0f; },
             .depth = [](vec2 at) { return at.x > 0.0f ? 10.0f : -1.0f; }}) {}

  static std::vector<places::Floe> MakeFloes() {
    std::vector<places::Floe> floes(OpenSea::kFloeCount);
    for (std::size_t i = 0; i < floes.size(); ++i) {
      floes[i].center = vec3(100.0f, 0.0f, 200.0f * static_cast<float>(i));
      floes[i].radius = 8.0f;
      floes[i].to_coast = vec2(-1.0f, 0.0f);
    }
    return floes;
  }

  void Run(float seconds) {
    for (float time = 0.0f; time < seconds - 1e-4f; time += kFrame) {
      sea.Update(kFrame, bear, effects, happenings);
      effects.Update(kFrame);
    }
  }
  long Count(Type type) const {
    return std::ranges::count_if(
        happenings, [type](const Happening& h) { return h.type == type; });
  }
  void FindLetter(int bottle) {
    bear.bear = sea.GetBottlePosition(bottle);
    Run(kFrame);
  }
};
}  // namespace

TEST_CASE("The letters are read in their order, whichever is found first",
          "[sea]") {
  Coast coast;
  REQUIRE(coast.sea.GetLetterCount() == OpenSea::kLetterCount);
  const int order[] = {3, 0, 4, 1, 2};
  int read = 0;
  for (int bottle : order) {
    CHECK_FALSE(coast.sea.IsChestKnown());
    coast.happenings.clear();
    coast.FindLetter(bottle);
    CHECK(coast.sea.IsBottleFound(bottle));
    REQUIRE(coast.Count(Type::kLetter) == 1);
    CHECK(coast.happenings[0].index == read);
    ++read;
    CHECK(coast.sea.GetLettersFound() == read);
    coast.Run(0.5f);  // only once
    CHECK(coast.Count(Type::kLetter) == 1);
  }
  CHECK(coast.sea.IsChestKnown());
  std::set<std::string> letters;
  for (int i = 0; i < OpenSea::kLetterCount; ++i) {
    letters.insert(OpenSea::GetLetter(i));
  }
  CHECK(letters.size() == static_cast<std::size_t>(OpenSea::kLetterCount));
}

TEST_CASE("The bear does not pick up a bottle while it tumbles", "[sea]") {
  Coast coast;
  coast.bear.can_collect = false;
  coast.FindLetter(1);
  CHECK(coast.sea.GetLettersFound() == 0);
}

TEST_CASE("The chest only opens for someone who read all letters", "[sea]") {
  Coast coast;
  coast.bear.bear = coast.sea.GetChestPosition();
  coast.Run(2.0f);
  CHECK_FALSE(coast.sea.IsChestOpened());
  CHECK(coast.Count(Type::kChestLocked) == 1);  // told once
  // And again when the bear comes back
  coast.bear.bear = vec3(-50.0f, 0.0f, 0.0f);
  coast.Run(0.1f);
  coast.bear.bear = coast.sea.GetChestPosition();
  coast.Run(0.1f);
  CHECK(coast.Count(Type::kChestLocked) == 2);

  for (int i = 0; i < OpenSea::kLetterCount; ++i) {
    coast.FindLetter(i);
  }
  coast.bear.bear = coast.sea.GetChestPosition();
  coast.Run(kFrame);
  CHECK(coast.sea.IsChestOpened());
  CHECK(coast.sea.GetLid() < 0.1f);
  coast.Run(3.0f);
  CHECK(coast.sea.GetLid() == 1.0f);
  CHECK(coast.Count(Type::kChestOpened) == 1);
  CHECK_FALSE(coast.sea.IsChestKnown());
}

TEST_CASE("The dolphins join a bear that swims far out", "[sea]") {
  Coast coast;
  coast.bear.bear = vec3(300.0f, 0.0f, 0.0f);
  SECTION("Not when it only stands there") {
    coast.Run(OpenSea::kDolphinWait + 2.0f);
    CHECK(coast.Count(Type::kDolphins) == 0);
  }
  SECTION("Not close to the shore") {
    coast.bear.swimming = true;
    coast.bear.bear.x = -5.0f;
    coast.Run(OpenSea::kDolphinWait + 2.0f);
    CHECK(coast.Count(Type::kDolphins) == 0);
  }
  SECTION("They stay for a while and leap") {
    coast.bear.swimming = true;
    coast.Run(OpenSea::kDolphinWait - 1.0f);
    CHECK(coast.Count(Type::kDolphins) == 0);
    coast.Run(10.0f);
    CHECK(coast.Count(Type::kDolphins) == 1);
    CHECK(coast.sea.HasCompany());
    bool in_air = false, in_water = false;
    for (int i = 0; i < 5 * 60; ++i) {
      coast.Run(kFrame);
      for (const OpenSea::Dolphin& dolphin : coast.sea.GetDolphins()) {
        REQUIRE(dolphin.visible);
        const float away = glm::distance(dolphin.position, coast.bear.bear);
        REQUIRE(away > 3.0f);  // not through the bear
        REQUIRE(away < 25.0f);
        in_air = in_air || dolphin.position.y > 1.0f;
        in_water = in_water || dolphin.position.y < -1.0f;
      }
    }
    CHECK(in_air);
    CHECK(in_water);
    CHECK_FALSE(coast.sea.TakeWakes().empty());
    CHECK(coast.sea.TakeWakes().empty());

    // Then they leave and do not come back right away
    coast.Run(OpenSea::kDolphinStay + 10.0f);
    CHECK_FALSE(coast.sea.HasCompany());
    CHECK_FALSE(coast.sea.GetDolphins()[0].visible);
    CHECK(coast.Count(Type::kDolphins) == 1);
    coast.Run(OpenSea::kDolphinPause);
    CHECK(coast.Count(Type::kDolphins) == 2);
  }
  SECTION("They leave when the bear goes ashore") {
    coast.bear.swimming = true;
    coast.Run(OpenSea::kDolphinWait + 10.0f);
    REQUIRE(coast.sea.HasCompany());
    coast.bear.swimming = false;
    coast.Run(1.0f);
    CHECK_FALSE(coast.sea.HasCompany());
  }
}

TEST_CASE("What was found at sea is saved and survives a restart",
          "[sea][save]") {
  Coast coast;
  coast.FindLetter(1);
  coast.sea.Reset();
  CHECK(coast.sea.SaveLetters() == "01000");
  Coast again;
  again.sea.Load(coast.sea.SaveLetters(), false);
  CHECK(again.sea.IsBottleFound(1));
  CHECK(again.sea.GetLettersFound() == 1);
  again.sea.Load("11111", true);
  CHECK(again.sea.IsChestOpened());
  CHECK(again.sea.GetLid() == 1.0f);
  again.sea.Load("?", false);
  CHECK(again.sea.GetLettersFound() == 0);
}

TEST_CASE("A sea without floes has nothing to find", "[sea]") {
  OpenSea sea({}, {.surface = [](vec2) { return 0.0f; },
                   .depth = [](vec2) { return 10.0f; }});
  Effects effects;
  std::vector<Happening> happenings;
  sea.Update(kFrame, {}, effects, happenings);
  CHECK_FALSE(sea.HasChest());
  CHECK_FALSE(sea.IsChestKnown());
  CHECK(happenings.empty());
}
