#include "Hud.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "../Scene/Dialog.hpp"
#include "../Scene/Honeycombs.hpp"
#include "../Scene/Notices.hpp"
#include "../Scene/OpenSea.hpp"
#include "../Scene/OpeningQuest.hpp"
#include "../Scene/RaceQuest.hpp"
#include "../Scene/SalmonQuest.hpp"
#include "../Scene/StonesQuest.hpp"
#include "../Util/Math.hpp"

namespace bibo::ui {

using scene::RaceQuest;
using scene::SalmonQuest;
using scene::StonesQuest;
using std::string;
using std::to_string;

namespace {
const float kBannerTime = 6.0f;    // how long the result of a quest is shown
const float kGoalDistance = 3.0f;  // closer than this the bear is there

/**
 * @return Seconds since the quest ended with a result, infinity if it did not
 */
template <typename Quest>
float ResultAge(const Quest& quest) {
  bool ended = quest.GetStage() == Quest::Stage::kIdle &&
               quest.GetOutcome() != Quest::Outcome::kNone;
  return ended ? quest.GetOutcomeAge() : std::numeric_limits<float>::infinity();
}

/**
 * @return The time to beat after the time that was just reached (the first
 * time there is none)
 */
template <typename Quest>
string BestTime(const Quest& quest) {
  if (quest.IsNewBest()) {
    return quest.GetCompletions() > 1 ? "  -  a new best time!" : "";
  }
  return "  -  best: " + RaceQuest::FormatTime(quest.GetBestTime());
}

string TalkTo(const string& speaker, const string& purpose) {
  return "Talk to " + speaker + " " + purpose + ".";
}

void SetBanner(Hud& hud, const string& banner, const string& detail,
               bool success) {
  hud.banner = banner;
  hud.banner_detail = detail;
  hud.banner_success = success;
}

void ShowResult(Hud& hud, const RaceQuest& race) {
  const string again = TalkTo(RaceQuest::kSpeaker, "to try again");
  switch (race.GetOutcome()) {
    case RaceQuest::Outcome::kCompleted:
      SetBanner(hud, "Race complete!",
                "Your time: " + RaceQuest::FormatTime(race.GetRaceTime()) +
                    BestTime(race),
                true);
      break;
    case RaceQuest::Outcome::kTooSlow:
      SetBanner(hud, "Race failed", "Out of time. " + again, false);
      break;
    case RaceQuest::Outcome::kLeftTrack:
      SetBanner(hud, "Race failed", "You left the track. " + again, false);
      break;
    case RaceQuest::Outcome::kFellIntoWater:
      SetBanner(hud, "Race failed", "You fell into the water. " + again, false);
      break;
    case RaceQuest::Outcome::kNone:
      break;
  }
}

void ShowResult(Hud& hud, const SalmonQuest& fishing) {
  const string points = to_string(fishing.GetScore()) + " points";
  if (fishing.GetOutcome() == SalmonQuest::Outcome::kCompleted) {
    SetBanner(hud, "Fishing complete!",
              points + " in " + RaceQuest::FormatTime(fishing.GetTime()) +
                  BestTime(fishing),
              true);
  } else {
    SetBanner(
        hud, "Stopped fishing",
        points + ". " + TalkTo(SalmonQuest::kSpeaker, "to go fishing again"),
        false);
  }
}

void ShowResult(Hud& hud, const StonesQuest& stones) {
  if (stones.GetOutcome() == StonesQuest::Outcome::kCompleted) {
    SetBanner(hud, "Quest complete!",
              stones.GetReport() == StonesQuest::Report::kTruth
                  ? "Chonk found its long lost snack stash"
                  : "Chonk will go and see for itself",
              true);
  } else {
    SetBanner(hud, "Stopped exploring",
              TalkTo(StonesQuest::kSpeaker, "to go to the stones again"),
              false);
  }
}

const char* NoticeKind(scene::Notice::Kind kind) {
  switch (kind) {
    case scene::Notice::Kind::kHoney:
      return "honey";
    case scene::Notice::Kind::kAchievement:
      return "achievement";
    case scene::Notice::Kind::kLetter:
      return "letter";
    case scene::Notice::Kind::kInfo:
      break;
  }
  return "info";
}

/**
 * What the bear collected and the card that tells about it
 */
void ShowFindings(Hud& hud, const HudSource& source) {
  if (source.honeycombs && source.honeycombs->GetCollectedCount() > 0) {
    const scene::Honeycombs& honeycombs = *source.honeycombs;
    hud.honey = to_string(honeycombs.GetCollectedCount()) + "/" +
                to_string(honeycombs.GetCount());
    if (const scene::Honeycombs::Perk* perk = honeycombs.GetNextPerk()) {
      hud.honey_next = string(perk->title) + " at " + to_string(perk->needed);
    }
  }
  if (source.sea && source.sea->GetLettersFound() > 0) {
    hud.letters = to_string(source.sea->GetLettersFound()) + "/" +
                  to_string(source.sea->GetLetterCount());
  }
  if (source.notice) {
    hud.notice_kind = NoticeKind(source.notice->kind);
    hud.notice_title = source.notice->title;
    hud.notice_text = source.notice->text;
  }
  hud.pop = source.pop;
}
}  // namespace

string DescribeWay(glm::vec3 way, glm::vec3 camera_forward) {
  glm::vec2 offset = math::Flat(way), forward = math::Flat(camera_forward);
  float distance = glm::length(offset);
  if (distance < kGoalDistance) {
    return "";
  }
  if (glm::length(forward) < 1e-4f) {
    forward = glm::vec2(0.0f, -1.0f);  // the camera looks straight down
  }
  glm::vec2 right(-forward.y, forward.x);
  // Clockwise from ahead: up, up right, right, ...
  const char* const arrows[] = {"\u2191", "\u2197", "\u2192", "\u2198",
                                "\u2193", "\u2199", "\u2190", "\u2196"};
  float angle = std::atan2(glm::dot(offset, right), glm::dot(offset, forward));
  int sector = static_cast<int>(std::floor(angle / (math::kTau / 8.0f) + 0.5f));
  return string(arrows[(sector + 8) % 8]) + "  " +
         to_string(static_cast<int>(std::round(distance))) + " m";
}

Hud BuildHud(const HudSource& source) {
  Hud hud;
  hud.prompt = source.prompt;
  const bool can_skip = source.opening && source.opening->CanSkip();
  if (can_skip) {
    hud.prompt = "Skip";
  }
  if (!hud.prompt.empty()) {
    hud.prompt_key = !source.gamepad ? "E" : can_skip ? "A" : "X";
  }
  hud.objective = source.stones.GetObjective();
  const bool in_opening = source.opening && source.opening->IsActive();
  if (in_opening) {
    hud.objective = source.opening->GetObjective();
  }
  const bool by_chance =
      !in_opening && hud.objective.empty() && !source.goal.empty();
  if (by_chance) {
    hud.objective = source.goal;
  }
  if (!hud.objective.empty()) {
    hud.objective_detail =
        DescribeWay(source.way_to_goal, source.camera_forward);
    if (by_chance && source.goal_time > 0.0f) {
      hud.objective_detail +=
          (hud.objective_detail.empty() ? "" : "   ") +
          to_string(static_cast<int>(std::ceil(source.goal_time))) + " s";
    }
    if (in_opening && source.opening->GetWhaleProgress() > 0.0f) {
      hud.objective_detail = to_string(static_cast<int>(
                                 100.0f * source.opening->GetWhaleProgress())) +
                             " %";
    }
  }
  ShowFindings(hud, source);

  const scene::Dialog& dialog = source.dialog;
  if (dialog.IsOpen()) {
    hud.speaker = dialog.GetSpeaker();
    hud.text = dialog.GetText();
    hud.can_continue = dialog.CanContinue();
    hud.continue_key = source.gamepad ? "A" : "E";
    if (dialog.IsChoosing()) {
      hud.choices = dialog.GetChoices();
      hud.selected_choice = dialog.GetSelectedChoice();
    }
  }

  const RaceQuest& race = source.race;
  int countdown = race.GetCountdownNumber();
  if (countdown >= 0) {
    hud.countdown = countdown > 0 ? to_string(countdown) : "GO!";
  }
  if (race.GetStage() == RaceQuest::Stage::kRacing) {
    hud.racing = true;
    hud.race_time = RaceQuest::FormatTime(race.GetRaceTime());
    hud.checkpoints = to_string(race.GetCheckpointsPassed()) + "/" +
                      to_string(race.GetCheckpointCount());
    hud.time_limit =
        to_string(static_cast<int>(RaceQuest::kTimeLimit) / 60) + " min";
  }

  const SalmonQuest& fishing = source.fishing;
  if (fishing.IsActive()) {
    hud.fishing = true;
    hud.fishing_time = RaceQuest::FormatTime(fishing.GetTime());
    hud.salmon = to_string(fishing.GetEatenCount()) + "/" +
                 to_string(fishing.GetPoolCount());
    hud.score = to_string(fishing.GetScore());
  }

  // The quest that ended last
  float race_age = ResultAge(race), fishing_age = ResultAge(fishing),
        stones_age = ResultAge(source.stones);
  float newest = std::min({race_age, fishing_age, stones_age});
  if (newest < kBannerTime) {
    if (newest == race_age) {
      ShowResult(hud, race);
    } else if (newest == fishing_age) {
      ShowResult(hud, fishing);
    } else {
      ShowResult(hud, source.stones);
    }
  }
  if (source.opening && source.opening->GetCompletedAge() < kBannerTime) {
    SetBanner(hud, "The whale is free!",
              "The island is all yours. Go wherever you like.", true);
  }
  return hud;
}

}  // namespace bibo::ui
