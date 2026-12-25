#ifndef BIBO_SCENE_HONEYCOMBS_HPP_
#define BIBO_SCENE_HONEYCOMBS_HPP_
#include <cstddef>
#include <functional>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <vector>

#include "BearAbilities.hpp"

namespace bibo {
namespace scene {
/**
 * Honeycombs that float all over the island for the bear to collect: they turn
 * and bob, fly into the arms of a bear that comes close, and stay collected.
 * The honey makes the bear stronger: with every kPerkStep of them it gets
 * better at something for good (swimming, jumping, running), the last one
 * leaves a golden trail behind it.
 *
 * Only the rules, the scene draws them.
 */
class Honeycombs {
 public:
  // How many there are on the island
  static constexpr int kCount = 30;
  // A perk for every this many
  static constexpr int kPerkStep = 8;
  // The bear collects one within this distance of its middle, and one flies to
  // the bear from this distance on
  static constexpr float kReach = 1.5f, kPull = 2.7f;
  // One that follows this soon after the last one belongs to the same row (the
  // sounds go up the scale)
  static constexpr float kRowTime = 4.0f;

  struct Perk {
    int needed;  // honeycombs
    const char* title;
    const char* text;
  };
  /**
   * What the honey gives, by the number of honeycombs it needs
   */
  static const std::vector<Perk>& GetPerks();

  explicit Honeycombs(const std::vector<glm::vec3>& spots);

  /**
   * @param bear The middle of the bear
   * @param can_collect false: they stay where they are (e.g. while it tumbles)
   * @return The honeycombs it collected in this update
   */
  std::vector<int> Update(float time_delta, glm::vec3 bear, bool can_collect);
  /**
   * The ones on their way to the bear go back
   */
  void Reset();

  int GetCount() const { return static_cast<int>(combs_.size()); }
  int GetCollectedCount() const { return collected_; }
  bool IsCollected(int index) const { return combs_[index].collected; }
  /**
   * @return How many it collected shortly after each other, 0 for the first one
   */
  int GetRow() const { return row_; }
  BearAbilities GetAbilities() const;
  /**
   * @return The perk that was reached with exactly this many, nullptr if none
   */
  static const Perk* FindPerk(int collected);
  /**
   * @return The next perk, nullptr if the bear has all of them
   */
  const Perk* GetNextPerk() const;

  /**
   * @return Where it belongs (also after it was collected)
   */
  glm::vec3 GetSpot(int index) const { return combs_[index].spot; }
  // Where it floats now, how it is turned
  glm::vec3 GetPosition(int index) const;
  glm::quat GetRotation(int index) const;
  /**
   * @return Where the closest one is that is left, -1 if there is none
   * @param accept Leaves out the ones it returns false for
   */
  int FindClosest(glm::vec3 position,
                  const std::function<bool(glm::vec3)>& accept = {}) const;

  /**
   * The collected ones as text ("0" or "1" for every one), to save them
   */
  std::string Save() const;
  /**
   * @param text Of Save, other characters are ignored
   */
  void Load(const std::string& text);

 private:
  struct Comb {
    glm::vec3 spot;
    glm::vec3 offset = glm::vec3(0.0f);  // on its way to the bear
    bool collected = false;
  };

  std::vector<Comb> combs_;
  int collected_ = 0;
  int row_ = 0;
  float since_last_ = 1e6f;
  float time_ = 0.0f;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_HONEYCOMBS_HPP_
