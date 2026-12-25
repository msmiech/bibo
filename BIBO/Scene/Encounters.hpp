#ifndef BIBO_SCENE_ENCOUNTERS_HPP_
#define BIBO_SCENE_ENCOUNTERS_HPP_
#include <cstdint>
#include <functional>
#include <glm/glm.hpp>
#include <random>
#include <vector>

#include "Effects.hpp"
#include "Happening.hpp"

namespace bibo {
namespace scene {
/**
 * What the bear comes across by chance while it roams the island: a star that
 * falls from the sky and has to be found before it goes out, fireflies that
 * lead to the closest honeycomb, a whale that comes up off the coast. One at a
 * time, with a pause in between, never during a quest. Which one comes when is
 * random, but the same for the same seed and the same way of the bear, so that
 * tests and recordings are repeatable.
 */
class Encounters {
 public:
  enum class Kind { kNone, kStar, kFireflies, kWhale };
  static constexpr int kKindCount = 3;

  // Seconds until the first one, and between two of them
  static constexpr float kFirst = 40.0f, kMinPause = 45.0f, kMaxPause = 90.0f;
  // The star: how long it falls, and how long it shines on the ground
  static constexpr float kStarFall = 2.4f, kStarTime = 60.0f;
  static constexpr float kStarMinDistance = 24.0f, kStarMaxDistance = 48.0f;
  static constexpr float kStarReach = 2.2f;
  // The fireflies give up after this time; they wait for the bear when it is
  // further behind them than kFireflyLead
  static constexpr float kFireflyTime = 90.0f, kFireflyLead = 8.0f;
  static constexpr float kFireflyRange = 140.0f;
  // The whale: from coming up to diving down again
  static constexpr float kWhaleTime = 17.0f;
  static constexpr float kWhaleMinDistance = 38.0f, kWhaleMaxDistance = 85.0f;
  static constexpr float kWhaleScale = 7.5f;

  /**
   * What the encounters need to know about the island
   */
  struct Island {
    // Could the bear walk there? height: of the ground
    std::function<bool(glm::vec2 position, float& height)> walkable;
    // Of the ground or the water
    std::function<float(glm::vec2 position)> surface;
    // Is there room for a whale around the position?
    std::function<bool(glm::vec2 position)> deep_water;
    // Can the point be seen from the other one (the ground is not between them)
    std::function<bool(glm::vec3 from, glm::vec3 to)> sight;
    // The closest honeycomb that is left, false if there is none
    std::function<bool(glm::vec3 position, glm::vec3& honeycomb)> honeycomb;
  };
  struct Situation {
    glm::vec3 bear = glm::vec3(0.0f);
    glm::vec3 heading = glm::vec3(0.0f, 0.0f, -1.0f);
    // The bear roams freely: not on a quest, in a conversation or tumbling
    bool roaming = true;
  };

  Encounters(Island island, std::uint32_t seed);

  void Update(float time_delta, const Situation& situation, Effects& effects,
              std::vector<Happening>& happenings);
  /**
   * None now, the next one comes after a while
   */
  void Reset();
  /**
   * Begins an encounter now (ends the one before)
   * @return false if there is no place for it around the bear
   */
  bool Start(Kind kind, const Situation& situation,
             std::vector<Happening>& happenings);

  Kind GetKind() const { return kind_; }
  float GetTime() const { return time_; }  // since it began
  /**
   * The star in the sky or on the ground, or the middle of the fireflies, or
   * the whale at the water surface
   */
  glm::vec3 GetPosition() const { return position_; }
  /**
   * @return true once the star is on the ground
   */
  bool HasLanded() const { return kind_ == Kind::kStar && time_ >= kStarFall; }
  /**
   * @return Seconds until the star on the ground goes out
   */
  float GetStarTimeLeft() const { return kStarFall + kStarTime - time_; }
  // The whale: where it swims, how far it is out of the water (0 to 1), how far
  // it bends down to dive (radians)
  glm::vec3 GetWhaleDirection() const { return direction_; }
  float GetWhaleRise() const;
  float GetWhalePitch() const;

 private:
  bool PlaceStar(const Situation& situation);
  bool PlaceFireflies(const Situation& situation);
  bool PlaceWhale(const Situation& situation);
  void UpdateStar(float time_delta, const Situation& situation,
                  Effects& effects, std::vector<Happening>& happenings);
  void UpdateFireflies(float time_delta, const Situation& situation,
                       Effects& effects, std::vector<Happening>& happenings);
  void UpdateWhale(float time_delta, Effects& effects,
                   std::vector<Happening>& happenings);
  void End();

  Island island_;
  std::uint32_t seed_;
  std::mt19937 random_;
  Kind kind_ = Kind::kNone, last_ = Kind::kNone;
  float next_ = kFirst;
  float time_ = 0.0f;
  float effect_time_ = 0.0f;
  int blows_ = 0;
  glm::vec3 position_ = glm::vec3(0.0f), from_ = glm::vec3(0.0f),
            target_ = glm::vec3(0.0f);
  glm::vec3 direction_ = glm::vec3(0.0f, 0.0f, 1.0f);
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_ENCOUNTERS_HPP_
