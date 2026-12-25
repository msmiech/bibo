#include <catch2/catch_test_macros.hpp>
#include <string>
#include <utility>
#include <vector>

#include "Scene/Honeycombs.hpp"
#include "Scene/Notices.hpp"
#include "Scene/OpenSea.hpp"
#include "Scene/OpeningQuest.hpp"
#include "Scene/RaceQuest.hpp"
#include "Scene/SalmonQuest.hpp"
#include "Scene/StonesQuest.hpp"
#include "UI/Hud.hpp"

using bibo::scene::Dialog;
using bibo::scene::DialogInput;
using bibo::scene::OpeningQuest;
using bibo::scene::RaceQuest;
using bibo::scene::SalmonQuest;
using bibo::scene::StonesQuest;
using bibo::ui::BuildHud;
using bibo::ui::DescribeWay;
using bibo::ui::Hud;
using glm::vec3;

namespace rules = bibo::scene::rules;

namespace {
const float kFrame = 1.0f / 60.0f;

/**
 * Plays a quest
 */
template <typename QuestType>
struct Played {
  QuestType quest;
  typename QuestType::Situation situation;

  template <typename... Arguments>
  explicit Played(Arguments&&... arguments)
      : quest(std::forward<Arguments>(arguments)...) {}

  void Update(float seconds = kFrame) {
    for (float time = 0.0f; time < seconds - 1e-4f; time += kFrame) {
      quest.Update(kFrame, situation);
      situation.interact = false;
      situation.dialog = DialogInput();
    }
  }

  void Confirm() {
    situation.dialog.confirm = true;
    Update();
  }

  /**
   * Talks and gives an answer
   */
  void Talk(int choice) {
    situation.interact = true;
    Update();
    const Dialog& dialog = quest.GetDialog();
    for (int i = 0; i < 20 && !dialog.IsChoosing(); ++i) {
      Confirm();
    }
    REQUIRE(dialog.IsChoosing());
    for (int i = 0; i < choice; ++i) {
      situation.dialog.navigate = 1;
      Update();
    }
    Confirm();
  }
};

/**
 * The three quests of the island, with the bear next to all of their animals
 */
struct Island {
  Played<RaceQuest> race{rules::FinishLine{.center = vec3(0.0f),
                                           .across = vec3(1.0f, 0.0f, 0.0f),
                                           .half_width = 8.0f},
                         vec3(0.0f, 0.0f, -1.0f)};
  Played<SalmonQuest> fishing{2};
  Played<StonesQuest> stones;
  Dialog dialog;

  Island() {
    race.situation.near_beaver = true;
    fishing.situation.near_mishka = true;
    stones.situation.near_chonk = true;
  }

  void Update(float seconds) {
    race.Update(seconds);
    fishing.Update(seconds);
    stones.Update(seconds);
  }

  void StartRace() {
    race.Talk(0);
    race.situation.at_start = true;
    race.Update();
    race.situation.at_start = false;
  }

  Hud Show(const std::string& prompt = "", bool gamepad = false) const {
    return BuildHud({.race = race.quest,
                     .fishing = fishing.quest,
                     .stones = stones.quest,
                     .dialog = dialog,
                     .prompt = prompt,
                     .way_to_goal = vec3(0.0f, 50.0f, -120.0f),
                     .gamepad = gamepad});
  }
};
}  // namespace

TEST_CASE("Without a quest the HUD only shows what the button does",
          "[quest][hud]") {
  Island island;
  CHECK(island.Show() == Hud());

  Hud expected;
  expected.prompt = "Talk to Bober";
  expected.prompt_key = "E";
  CHECK(island.Show("Talk to Bober") == expected);
  expected.prompt_key = "X";
  CHECK(island.Show("Talk to Bober", true) == expected);
}

TEST_CASE("The HUD shows the conversation and its answers", "[quest][hud]") {
  Island island;
  island.dialog.Open("Bober", {"Hi!"}, {"Yes", "No"});
  Hud hud = island.Show();
  CHECK(hud.speaker == "Bober");
  CHECK(hud.text.empty());
  CHECK(hud.choices.empty());  // not before the question appeared

  island.dialog.Update(5.0f, DialogInput());
  DialogInput down;
  down.navigate = 1;
  island.dialog.Update(kFrame, down);
  hud = island.Show();
  CHECK(hud.text == "Hi!");
  CHECK(hud.choices == std::vector<std::string>{"Yes", "No"});
  CHECK(hud.selected_choice == 1);
  CHECK(hud.continue_key == "E");
  CHECK(island.Show("", true).continue_key == "A");
}

TEST_CASE("The HUD follows the race from the countdown to its result",
          "[quest][hud]") {
  Island island;
  island.StartRace();
  CHECK(island.Show().countdown == "3");
  CHECK_FALSE(island.Show().racing);

  island.race.Update(RaceQuest::kCountdownSeconds + 0.05f);
  Hud hud = island.Show();
  CHECK(hud.countdown == "GO!");
  CHECK(hud.racing);
  CHECK(hud.race_time.starts_with("0:00."));
  CHECK(hud.checkpoints == "0/" + std::to_string(rules::kCheckpointCount));
  CHECK(hud.time_limit == "2 min");

  SECTION("Won, the first time there is no time to beat") {
    for (glm::vec2 checkpoint : rules::kCheckpoints) {
      island.race.situation.bear = vec3(checkpoint.x, 1.0f, checkpoint.y);
      island.race.Update(1.0f);
    }
    island.race.situation.bear = vec3(0.0f, 1.0f, -0.5f);
    island.race.Update();
    hud = island.Show();
    CHECK_FALSE(hud.racing);
    CHECK(hud.banner == "Race complete!");
    CHECK(hud.banner_success);
    CHECK(hud.banner_detail ==
          "Your time: " +
              RaceQuest::FormatTime(island.race.quest.GetRaceTime()));
    island.Update(6.1f);
    CHECK(island.Show().banner.empty());  // only for a while
  }
  SECTION("Lost, with the reason") {
    island.race.situation.swimming = true;
    island.race.Update();
    hud = island.Show();
    CHECK(hud.banner == "Race failed");
    CHECK_FALSE(hud.banner_success);
    CHECK(hud.banner_detail ==
          "You fell into the water. Talk to Bober to try again.");
  }
}

TEST_CASE("The HUD shows the best time after fishing again", "[quest][hud]") {
  Island island;
  Played<SalmonQuest>& fishing = island.fishing;
  auto fish = [&](float seconds) {
    fishing.Talk(0);
    fishing.situation.eaten_pool = 0;
    fishing.Update();
    fishing.situation.eaten_pool = -1;
    fishing.Update(seconds);
    Hud hud = island.Show();
    CHECK(hud.fishing);
    CHECK(hud.salmon == "1/2");
    CHECK(hud.score == std::to_string(SalmonQuest::kSalmonPoints));
    fishing.situation.eaten_pool = 1;
    fishing.Update();
    fishing.situation.eaten_pool = -1;
  };
  fish(3.0f);
  Hud hud = island.Show();
  CHECK_FALSE(hud.fishing);
  CHECK(hud.banner == "Fishing complete!");
  CHECK(hud.banner_success);
  const std::string best = RaceQuest::FormatTime(fishing.quest.GetTime());
  CHECK(hud.banner_detail == "200 points in " + best);

  SECTION("Slower") {
    fish(4.0f);
    CHECK(island.Show().banner_detail.ends_with("  -  best: " + best));
  }
  SECTION("Faster") {
    fish(2.0f);
    CHECK(island.Show().banner_detail.ends_with("  -  a new best time!"));
  }
}

TEST_CASE("The HUD shows the goal of the stones quest and the way there",
          "[quest][hud]") {
  Island island;
  island.stones.Talk(0);
  Hud hud = island.Show();
  CHECK(hud.objective == "Explore the stone circle on the hill");
  CHECK(hud.objective_detail == "\u2191  120 m");
}

TEST_CASE("The result of the quest that ended last is shown", "[quest][hud]") {
  Island island;
  island.fishing.Talk(0);
  island.fishing.Update(2.0f);  // the line in passing goes away
  island.fishing.Talk(1);       // enough
  CHECK(island.Show().banner == "Stopped fishing");
  CHECK(island.Show().banner_detail ==
        "0 points. Talk to Mishka to go fishing again.");

  island.StartRace();
  island.race.Update(RaceQuest::kCountdownSeconds + 0.05f);
  island.race.situation.swimming = true;
  island.race.Update();
  CHECK(island.Show().banner == "Race failed");
  // The race ended 5 seconds ago, then the bear gave up on the stones
  island.stones.Talk(0);
  island.stones.Update(5.0f);
  island.Update(5.0f);
  island.stones.Talk(1);
  CHECK(island.Show().banner == "Stopped exploring");
  CHECK(island.Show().banner_detail ==
        "Talk to Chonk to go to the stones again.");
}

TEST_CASE("The arrow points to the goal, seen from the camera", "[hud]") {
  const vec3 north(0.0f, 0.0f, -1.0f), east(1.0f, 0.0f, 0.0f);
  CHECK(DescribeWay(10.0f * north, north) == "\u2191  10 m");
  CHECK(DescribeWay(10.0f * east, north) == "\u2192  10 m");
  CHECK(DescribeWay(-10.0f * north, north) == "\u2193  10 m");
  CHECK(DescribeWay(-10.0f * east, north) == "\u2190  10 m");
  CHECK(DescribeWay(10.0f * (north + east), north) == "\u2197  14 m");
  CHECK(DescribeWay(10.0f * north, east) == "\u2190  10 m");
  // The height does not count, and at the goal there is nothing to show
  CHECK(DescribeWay(vec3(0.0f, 80.0f, -10.0f), north) == "\u2191  10 m");
  CHECK(DescribeWay(vec3(2.0f, 80.0f, 0.0f), north).empty());
  // The camera looks straight down
  CHECK(DescribeWay(10.0f * north, vec3(0.0f, -1.0f, 0.0f)) == "\u2191  10 m");
}

TEST_CASE("The HUD shows what the bear found and what comes next", "[hud]") {
  using bibo::scene::Honeycombs;
  using bibo::scene::Notice;
  using bibo::scene::OpenSea;
  Island island;
  Honeycombs honeycombs{std::vector<vec3>(Honeycombs::kCount)};
  OpenSea sea(std::vector<bibo::scene::places::Floe>(OpenSea::kFloeCount),
              {.surface = [](glm::vec2) { return 0.0f; },
               .depth = [](glm::vec2) { return 5.0f; }});
  const Notice notice{Notice::Kind::kAchievement, "Ouch!", "Bump"};
  bibo::ui::HudSource source{.race = island.race.quest,
                             .fishing = island.fishing.quest,
                             .stones = island.stones.quest,
                             .dialog = island.dialog,
                             .honeycombs = &honeycombs,
                             .sea = &sea};
  CHECK(BuildHud(source) == Hud());  // nothing found, nothing to show

  honeycombs.Load("111");
  sea.Load("01001", false);
  source.notice = &notice;
  source.pop = "Checkpoint 1/8";
  Hud hud = BuildHud(source);
  CHECK(hud.honey == "3/30");
  CHECK(hud.honey_next == "Strong paws at 8");
  CHECK(hud.letters == "2/5");
  CHECK(hud.notice_kind == "achievement");
  CHECK(hud.notice_title == "Ouch!");
  CHECK(hud.notice_text == "Bump");
  CHECK(hud.pop == "Checkpoint 1/8");
  honeycombs.Load(std::string(Honeycombs::kCount, '1'));
  hud = BuildHud(source);
  CHECK(hud.honey == "30/30");
  CHECK(hud.honey_next.empty());
}

TEST_CASE("A goal by chance is shown with its time, unless a quest has one",
          "[quest][hud]") {
  Island island;
  bibo::ui::HudSource source{.race = island.race.quest,
                             .fishing = island.fishing.quest,
                             .stones = island.stones.quest,
                             .dialog = island.dialog,
                             .way_to_goal = vec3(0.0f, 0.0f, -10.0f),
                             .goal = "Find the fallen star",
                             .goal_time = 41.2f};
  CHECK(BuildHud(source).objective == "Find the fallen star");
  CHECK(BuildHud(source).objective_detail == "\u2191  10 m   42 s");
  source.goal_time = 0.0f;
  CHECK(BuildHud(source).objective_detail == "\u2191  10 m");
  island.stones.Talk(0);
  CHECK(BuildHud(source).objective == island.stones.quest.GetObjective());
}

TEST_CASE("The HUD leads through the opening quest", "[quest][hud][opening]") {
  Island island;
  Played<OpeningQuest> opening;
  opening.quest.Begin();
  opening.situation.guides_here = true;
  auto show = [&](bool gamepad = false) {
    return BuildHud({.race = island.race.quest,
                     .fishing = island.fishing.quest,
                     .stones = island.stones.quest,
                     .dialog = island.dialog,
                     .way_to_goal = vec3(0.0f, 0.0f, -10.0f),
                     .gamepad = gamepad,
                     .goal = "Find the fallen star",
                     .opening = &opening.quest});
  };
  auto play_until = [&](OpeningQuest::Stage stage) {
    for (int i = 0; i < 100 && opening.quest.GetStage() != stage; ++i) {
      opening.Confirm();
    }
    REQUIRE(opening.quest.GetStage() == stage);
  };
  // Asleep there is nothing to do yet, not even by chance
  CHECK(show().objective.empty());

  play_until(OpeningQuest::Stage::kFollowing);
  CHECK(show().objective == opening.quest.GetObjective());
  CHECK(show().objective_detail == "\u2191  10 m");
  CHECK(show().prompt.empty());

  opening.situation.at_lookout = true;
  opening.Update();
  CHECK(show().prompt.empty());
  opening.Update(OpeningQuest::kSkipDelay + 0.1f);
  CHECK(show().prompt == "Skip");
  CHECK(show().prompt_key == "E");
  CHECK(show(true).prompt_key == "A");

  opening.situation.at_bay = true;
  play_until(OpeningQuest::Stage::kPushing);
  opening.situation.whale_progress = 0.42f;
  opening.Update();
  CHECK(show().objective_detail == "42 %");

  opening.situation.whale_progress = 1.0f;
  opening.situation.whale_gone = true;
  play_until(OpeningQuest::Stage::kIdle);
  CHECK(show().banner == "The whale is free!");
  opening.Update(30.0f);
  CHECK(show().banner.empty());
  CHECK(show().objective == "Find the fallen star");
}
