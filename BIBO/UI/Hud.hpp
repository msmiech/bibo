#ifndef BIBO_UI_HUD_HPP_
#define BIBO_UI_HUD_HPP_
#include <glm/glm.hpp>
#include <string>
#include <vector>

namespace bibo {
namespace scene {
class Dialog;
class Honeycombs;
class OpenSea;
class OpeningQuest;
class RaceQuest;
class SalmonQuest;
class StonesQuest;
struct Notice;
}  // namespace scene

namespace ui {
/**
 * What the HUD of the quests shows (see Menu::SetHud)
 */
struct Hud {
  bool visible = false;
  // What the player can do here, e.g. "Talk to the beaver" with the key "E"
  // (empty: nothing)
  std::string prompt, prompt_key;
  // A conversation: who talks (empty: no conversation), the text so far, the
  // answers to choose from
  std::string speaker, text;
  bool can_continue = false;  // the page is complete, continue_key goes on
  std::string continue_key;
  std::vector<std::string> choices;
  int selected_choice = 0;
  // The countdown before a race: "3", "2", "1", "GO!" (empty: none)
  std::string countdown;
  // The race: its time, the checkpoints passed and the time limit
  bool racing = false;
  std::string race_time, checkpoints, time_limit;
  // Fishing for Mishka: the time, the salmon eaten of all ("2/6") and the
  // points
  bool fishing = false;
  std::string fishing_time, salmon, score;
  // The goal of the quest that is on (e.g. "Explore the stone circle on the
  // hill"), or of something the bear came across, and the way there ("120 m"
  // with an arrow)
  std::string objective, objective_detail;
  // The result of the race or of fishing for a while after it ended (empty:
  // none)
  std::string banner, banner_detail;
  bool banner_success = false;
  // What the bear collected: the honeycombs ("7/30") and what the next ones
  // give, the letters of the captain ("2/5"), empty: none yet
  std::string honey, honey_next, letters;
  // A card that tells about something (scene::Notice), empty: none
  std::string notice_kind;  // "info", "honey", "achievement" or "letter"
  std::string notice_title, notice_text;
  // A short word in the middle, e.g. "Checkpoint 3/8" (empty: none)
  std::string pop;

  bool operator==(const Hud&) const = default;
};

/**
 * What the HUD is made of
 */
struct HudSource {
  const scene::RaceQuest& race;
  const scene::SalmonQuest& fishing;
  const scene::StonesQuest& stones;
  const scene::Dialog& dialog;  // the one that is shown
  std::string prompt;           // see Hud::prompt
  // From the bear to the goal, and where the camera looks
  glm::vec3 way_to_goal = glm::vec3(0.0f);
  glm::vec3 camera_forward = glm::vec3(0.0f, 0.0f, -1.0f);
  bool gamepad = false;  // the names of its buttons instead of the keys
  // What the bear finds (nullptr: nothing of it is shown)
  const scene::Honeycombs* honeycombs = nullptr;
  const scene::OpenSea* sea = nullptr;
  const scene::Notice* notice = nullptr;
  std::string pop;
  // A goal outside of the quests, and the seconds left for it (0: any time)
  std::string goal;
  float goal_time = 0.0f;
  // How the game begins (nullptr: nothing of it is shown)
  const scene::OpeningQuest* opening = nullptr;
};

/**
 * @return The quests on the HUD (visible is not set): what the player can do
 * near an animal, the conversation, the countdown, the race, fishing and the
 * result of the quest that ended last
 */
Hud BuildHud(const HudSource& source);

/**
 * @return How far it is and an arrow in the direction, seen from the camera
 * ("120 m" after the arrow), empty at the goal
 */
std::string DescribeWay(glm::vec3 way, glm::vec3 camera_forward);
}  // namespace ui
}  // namespace bibo

#endif  // BIBO_UI_HUD_HPP_
