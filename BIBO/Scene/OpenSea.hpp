#ifndef BIBO_SCENE_OPENSEA_HPP_
#define BIBO_SCENE_OPENSEA_HPP_
#include <functional>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <vector>

#include "Effects.hpp"
#include "Happening.hpp"
#include "Places.hpp"

namespace bibo {
namespace scene {
/**
 * What there is to do off the coast: ice floes that the bear can climb onto,
 * bottles with the letters of Captain Pelle (some drift in the water, some lie
 * on the floes) and, on the farthest floe, the captain's chest. It only opens
 * for someone who read all of the letters. A pod of dolphins joins the bear
 * when it swims far enough out and leaps around it for a while.
 *
 * Only the rules and the motion, the scene draws them.
 */
class OpenSea {
 public:
  static constexpr int kLetterCount = 5;
  // A floe for every letter and one for the chest
  static constexpr int kFloeCount = kLetterCount + 1;
  static constexpr int kDolphinCount = 3;
  // The bear picks up a bottle within this distance of its middle
  static constexpr float kBottleReach = 2.2f, kChestReach = 3.6f;
  // The dolphins come after the bear swam in deep water for this long, stay
  // this long and do not come again before kDolphinPause (seconds)
  static constexpr float kDolphinWait = 5.0f, kDolphinStay = 32.0f,
                         kDolphinPause = 70.0f;
  static constexpr float kDolphinDepth = 4.0f;  // of the water
  // Size of the models in the world
  static constexpr float kDolphinScale = 1.35f, kBottleScale = 0.55f,
                         kChestScale = 1.6f;
  // Of the radius of a floe: how high its top is above the water
  static constexpr float kFloeTop = 0.13f;

  struct Sea {
    // Height of the water surface now, with its waves
    std::function<float(glm::vec2 position)> surface;
    // How deep the calm water is there, negative on land
    std::function<float(glm::vec2 position)> depth;
  };
  struct Situation {
    glm::vec3 bear = glm::vec3(0.0f);  // its middle
    bool swimming = false;
    // It can pick something up (it is not tumbling, in a conversation, ...)
    bool can_collect = true;
  };
  struct Dolphin {
    glm::vec3 position = glm::vec3(0.0f);
    glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    float bend = 0.0f;  // of the tail, up (radians)
    bool visible = false;
    bool in_air = false;
  };
  /**
   * Something that moves the water
   */
  struct Wake {
    glm::vec2 position;
    float radius, amount;
  };

  OpenSea(std::vector<places::Floe> floes, Sea sea);

  void Update(float time_delta, const Situation& situation, Effects& effects,
              std::vector<Happening>& happenings);
  /**
   * The dolphins are gone; what was found stays found
   */
  void Reset();

  const std::vector<places::Floe>& GetFloes() const { return floes_; }
  int GetLetterCount() const { return static_cast<int>(bottles_.size()); }
  int GetLettersFound() const;
  bool IsBottleFound(int index) const { return bottles_[index].found; }
  glm::vec3 GetBottlePosition(int index) const;
  glm::quat GetBottleRotation(int index) const;
  /**
   * @param letter 0 to kLetterCount - 1: they are read in this order, whichever
   * bottle is found first
   */
  static const char* GetLetter(int letter);

  bool HasChest() const { return !floes_.empty(); }
  glm::vec3 GetChestPosition() const { return chest_; }
  glm::quat GetChestRotation() const;
  bool IsChestOpened() const { return chest_opened_; }
  /**
   * @return true once all letters were read and until the chest is opened: the
   * bear knows where to go
   */
  bool IsChestKnown() const {
    return HasChest() && !chest_opened_ &&
           GetLettersFound() == GetLetterCount();
  }
  /**
   * @return 0 closed to 1 open
   */
  float GetLid() const { return lid_; }

  const std::vector<Dolphin>& GetDolphins() const { return dolphins_; }
  /**
   * @return true while the dolphins swim around the bear
   */
  bool HasCompany() const { return pod_ == Pod::kHere; }
  std::vector<Wake> TakeWakes();

  /**
   * The bottles that were found as text ("0" or "1" for every one)
   */
  std::string SaveLetters() const;
  void Load(const std::string& letters, bool chest_opened);

 private:
  enum class Pod { kAway, kComing, kHere, kLeaving };
  struct Bottle {
    glm::vec3 place;       // on a floe: on its top, otherwise at the sea level
    bool drifting = true;  // in the water
    bool found = false;
    float glint = 0.0f;  // seconds until it sparkles again
  };

  void UpdateBottles(float time_delta, const Situation& situation,
                     Effects& effects, std::vector<Happening>& happenings);
  void UpdateChest(float time_delta, const Situation& situation,
                   Effects& effects, std::vector<Happening>& happenings);
  void UpdateDolphins(float time_delta, const Situation& situation,
                      Effects& effects, std::vector<Happening>& happenings);

  std::vector<places::Floe> floes_;
  Sea sea_;
  std::vector<Bottle> bottles_;
  glm::vec3 chest_ = glm::vec3(0.0f);
  float chest_yaw_ = 0.0f;
  bool chest_opened_ = false;
  bool chest_touched_ = false;  // it said that it is locked
  float lid_ = 0.0f;

  Pod pod_ = Pod::kAway;
  // since it came, or since it left (it may come right away at first)
  float pod_time_ = kDolphinPause;
  float swim_time_ = 0.0f;  // of the bear in deep water
  float pod_angle_ = 0.0f;
  float pod_radius_ = 0.0f;
  std::vector<Dolphin> dolphins_;

  float time_ = 0.0f;
  std::vector<Wake> wakes_;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_OPENSEA_HPP_
