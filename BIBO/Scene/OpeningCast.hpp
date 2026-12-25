#ifndef BIBO_SCENE_OPENINGCAST_HPP_
#define BIBO_SCENE_OPENINGCAST_HPP_
#include <functional>
#include <glm/glm.hpp>
#include <vector>

#include "Badger.hpp"
#include "OpeningQuest.hpp"
#include "Raccoon.hpp"
#include "Seagull.hpp"
#include "Squirrel.hpp"
#include "TrailGuide.hpp"
#include "Whale.hpp"

namespace bibo {
namespace scene {
/**
 * The animals of the OpeningQuest and where they are in its stages: the
 * raccoons Pip and Mo, who wake up the bear and run ahead of it along the dawn
 * trail, the stranded whale, and the animals that gathered around it on the
 * beach. Afterwards they go home and disappear where nobody sees it.
 *
 * It measures how far the bear came (Describe) for the quest.
 */
class OpeningCast {
 public:
  /**
   * Where it happens
   */
  struct Stage {
    glm::vec2 den = glm::vec2(0.0f), den_facing = glm::vec2(1.0f, 0.0f);
    glm::vec2 lookout = glm::vec2(0.0f), bay = glm::vec2(0.0f);
    glm::vec2 to_sea = glm::vec2(1.0f, 0.0f);  // in the bay
    // From the den up to the lookout, and from there down to the bay
    std::vector<glm::vec3> trail_up, trail_down;
  };
  /**
   * What the animals know about the island
   */
  struct Island {
    Raccoon::Ground raccoons;  // they wade a bit when they push the whale
    Roamer::Ground wild;
    Seagull::Ground shore;
    Seagull::Surface surface;
    Whale::Height ground, water;
  };
  struct Viewer {
    glm::vec3 bear = glm::vec3(0.0f), bear_head = glm::vec3(0.0f);
    glm::vec3 bear_direction = glm::vec3(0.0f, 0.0f, 1.0f);
    // The player moves the bear towards there (length 0 to 1)
    glm::vec3 bear_heading = glm::vec3(0.0f);
    // Does the camera see the point?
    std::function<bool(glm::vec3 point)> sees;
  };

  // Mo is round
  static constexpr float kMoGirth = 1.22f;
  static constexpr int kHelpers = 2, kSquirrels = 3, kBadgers = 2, kGulls = 4;
  // The bear is at the lookout this close to its middle, at the whale this
  // close to its nose
  static constexpr float kLookoutRadius = 4.5f, kWhaleRadius = 11.0f;
  // Pip and Mo run this far ahead of the bear
  static constexpr float kLead = 7.5f;

  OpeningCast(Stage stage, const Island& island);

  /**
   * As at the beginning of the quest
   * @param playing false: the quest is not played, nobody is there
   */
  void Reset(bool playing);
  /**
   * @param quest In which stage it is now
   */
  void Update(float time_delta, const OpeningQuest& quest,
              const Viewer& viewer);
  /**
   * How far the bear and the others are, for the next update of the quest
   */
  void Describe(OpeningQuest::Situation& situation) const;

  Raccoon& GetPip() { return raccoons_[0]; }
  Raccoon& GetMo() { return raccoons_[1]; }
  Whale& GetWhale() { return whale_; }
  const Whale& GetWhale() const { return whale_; }
  /**
   * Pip, Mo and the raccoons at the whale
   */
  std::vector<Raccoon>& GetRaccoons() { return raccoons_; }
  const std::vector<Raccoon>& GetRaccoons() const { return raccoons_; }
  std::vector<Squirrel>& GetSquirrels() { return squirrels_; }
  const std::vector<Squirrel>& GetSquirrels() const { return squirrels_; }
  std::vector<Badger>& GetBadgers() { return badgers_; }
  const std::vector<Badger>& GetBadgers() const { return badgers_; }
  std::vector<Seagull>& GetSeagulls() { return seagulls_; }
  const std::vector<Seagull>& GetSeagulls() const { return seagulls_; }
  const Stage& GetStage() const { return stage_; }
  /**
   * @return Where the bear has to go next (on the ground plane)
   */
  glm::vec2 GetGoal() const;
  /**
   * @param distance From the bear
   * @return A point farther along the trail that the bear follows (or is about
   * to follow)
   */
  glm::vec2 PointAhead(float distance) const;

 private:
  // A point in the bay: towards the sea and to the right side (seen from the
  // land)
  glm::vec2 InBay(float to_sea, float right) const;
  /**
   * Pip and Mo in the stage of the quest
   */
  void Guide(const OpeningQuest& quest, const Viewer& viewer);
  void LeadAlong(const TrailGuide& trail);
  /**
   * Next to each other in front of the bear
   */
  void StandBefore(glm::vec2 bear, glm::vec2 direction, float speed);
  /**
   * The raccoons that were at the whale before the bear
   */
  void Help(const OpeningQuest& quest, const Viewer& viewer);
  void Gather();
  /**
   * They go home, whoever is out of sight is gone
   */
  void Disperse(const Viewer& viewer);

  Stage stage_;
  TrailGuide up_, down_;
  Whale whale_;
  std::vector<Raccoon> raccoons_;
  std::vector<Squirrel> squirrels_;
  std::vector<Badger> badgers_;
  std::vector<Seagull> seagulls_;
  OpeningQuest::Stage quest_stage_ = OpeningQuest::Stage::kIdle;
  bool gathered_ = false;    // the animals are at the whale
  bool dispersing_ = false;  // they go home
  // Where the bear is in a conversation and where it looks at the raccoons
  glm::vec2 meeting_ = glm::vec2(0.0f), meeting_direction_ = glm::vec2(1.0f);
  glm::vec3 bear_ = glm::vec3(0.0f);
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_OPENINGCAST_HPP_
