#ifndef BIBO_SCENE_ADVENTURE_HPP_
#define BIBO_SCENE_ADVENTURE_HPP_
#include <glm/glm.hpp>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "../Physics/Physics.hpp"
#include "../Util/SaveFile.hpp"
#include "Achievements.hpp"
#include "Ambience.hpp"
#include "BearAbilities.hpp"
#include "BearCharacter.hpp"
#include "BearFeedback.hpp"
#include "Effects.hpp"
#include "Encounters.hpp"
#include "Events.hpp"
#include "Honeycombs.hpp"
#include "Notices.hpp"
#include "OpenSea.hpp"

namespace bibo {
namespace world {
class World;
}
namespace scene {
class CreatureRenderer;

/**
 * Everything there is to do and to see for the bear outside of the quests, on
 * top of what the quests do: the effects that answer what the player does
 * (Effects, BearFeedback), the honeycombs, the open sea with its floes, letters
 * and dolphins (OpenSea), the encounters by chance (Encounters), the
 * achievements and the cards that tell about all of it (Notices). It only
 * connects these classes with the island and each other, their rules are in
 * them.
 *
 * What the bear found and achieved survives a restart of the run, and with
 * Save and Load the end of the program.
 */
class Adventure {
 public:
  /**
   * What the bear does in this frame, besides what its BearCharacter says
   */
  struct Situation {
    bool in_control = true;  // no conversation and no cutscene
    bool on_quest = false;
    // ... on the opening quest: nothing to find or discover yet
    bool opening = false;
    bool racing = false;
    bool ate_salmon = false;
    // Of the race that runs or ran last
    float race_time = 0.0f;
    std::size_t checkpoint = 0, checkpoint_count = 0;
    // The marker above the one the bear talks to
    std::optional<glm::vec3> partner;
    glm::vec3 camera = glm::vec3(0.0f);
    glm::vec3 camera_forward = glm::vec3(0.0f, 0.0f, -1.0f);
  };
  /**
   * Somewhere to go, for the HUD
   */
  struct Goal {
    std::string text;
    glm::vec3 position = glm::vec3(0.0f);
    float time_left = 0.0f;  // seconds, 0: as long as it takes
  };
  /**
   * A short word that pops up in the middle, e.g. "Checkpoint 3/8"
   */
  struct Pop {
    std::string text;
    float time_left = 0.0f;
  };

  // The fallen star makes the bear faster for this time (seconds)
  static constexpr float kStarPower = 20.0f, kStarSpeed = 1.3f;
  // The flippers of the captain make it swim this much faster for good
  static constexpr float kFlippers = 1.3f;
  static constexpr float kPopTime = 1.3f;

  /**
   * @param world, physics Must stay alive as long as the adventure. The ice
   * floes are added to the physics world.
   */
  Adventure(const world::World& world, physics::PhysicsWorld& physics);
  ~Adventure();
  Adventure(const Adventure&) = delete;
  Adventure& operator=(const Adventure&) = delete;

  /**
   * Behind the main menu nobody plays: nothing is found, counted or shown and
   * no encounter begins, only the butterflies and the effects go on
   */
  void SetPlaying(bool playing) { playing_ = playing; }
  /**
   * @param events What happened on the quests in this frame
   */
  void Update(float time_delta, const Situation& situation,
              const BearCharacter& bear, std::span<const SceneEvent> events);
  /**
   * @return What happened since the last call
   */
  std::vector<Happening> TakeHappenings();
  /**
   * @return What moved the water since the last call
   */
  std::vector<OpenSea::Wake> TakeWakes() { return sea_.TakeWakes(); }
  /**
   * The run begins again: the encounters end, what was found stays found
   */
  void Restart();

  /**
   * Adds everything that is drawn as a model
   * @param eye What is far away from it is left out
   */
  void Place(CreatureRenderer& creatures, glm::vec3 eye) const;

  /**
   * How well the bear moves with what it found so far
   */
  BearAbilities GetAbilities() const;

  // For the HUD
  std::optional<Goal> GetGoal() const;
  const Notice* GetNotice() const { return notices_.GetShown(); }
  const Pop& GetPop() const { return pop_; }

  const Effects& GetEffects() const { return effects_; }
  Effects& GetEffects() { return effects_; }
  const Honeycombs& GetHoneycombs() const { return honeycombs_; }
  const OpenSea& GetSea() const { return sea_; }
  Encounters& GetEncounters() { return encounters_; }
  const Encounters& GetEncounters() const { return encounters_; }
  const Achievements& GetAchievements() const { return achievements_; }

  void Save(SaveFile& file) const;
  void Load(const SaveFile& file);
  /**
   * @return true if something was found or achieved since the last call that
   * must not be lost
   */
  bool TakeUnsaved();

 private:
  Encounters::Island MakeIsland();
  glm::vec3 GroundColor(glm::vec3 position) const;
  void AnswerQuests(const Situation& situation, glm::vec3 bear,
                    std::span<const SceneEvent> events);
  /**
   * The statistics, the cards and what pops up for what happened
   * @param first The first new one in happenings_
   */
  void CountHappenings(std::size_t first);
  void VisitPlaces(glm::vec3 bear);
  void TellAchievements();
  void PopUp(const std::string& text) { pop_ = {text, kPopTime}; }

  const world::World& world_;
  physics::PhysicsWorld& physics_;
  std::vector<physics::BodyHandle> bodies_;

  Effects effects_;
  BearFeedback feedback_;
  Honeycombs honeycombs_;
  OpenSea sea_;
  Encounters encounters_;
  Ambience ambience_;
  Achievements achievements_;
  Notices notices_;
  Pop pop_;
  std::vector<Happening> happenings_;

  std::string visited_;  // per point of interest: "1" if the bear was there
  glm::vec3 bear_ = glm::vec3(0.0f);
  bool playing_ = true;
  bool on_quest_ = false;
  bool opening_ = false;  // no honeycombs yet
  bool at_sea_ = false;   // on or close to the water
  bool told_about_sea_ = false;
  bool whale_seen_ = false;
  float star_power_ = 0.0f;  // seconds left
  float glitter_time_ = 0.0f;
  bool unsaved_ = false;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_ADVENTURE_HPP_
