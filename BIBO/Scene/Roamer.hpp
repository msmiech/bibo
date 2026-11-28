#ifndef BIBO_SCENE_ROAMER_HPP_
#define BIBO_SCENE_ROAMER_HPP_
#include <cmath>
#include <cstdint>
#include <functional>
#include <glm/glm.hpp>
#include <random>
#include <vector>

#include "Actor.hpp"

namespace bibo {
namespace scene {
/**
 * A wild animal on four legs that roams around its den (the squirrels and the
 * badgers): it goes to a spot nearby, is busy there for a while (Squirrel and
 * Badger say with what) and goes on. When the bear comes closer it stops and
 * watches it, when the bear comes too close it runs away until it is safe. It
 * is only in the world while the bear is around (Wildlife settles it at a den
 * and lets it leave again). Only the behavior, the scene draws it
 * (FurryRenderer).
 */
class Roamer : public Animal {
 public:
  /**
   * Can it walk at a point of the ground plane?
   * @param height The height of the ground there
   */
  using Ground = std::function<bool(glm::vec2 position, float& height)>;
  /**
   * Is the way between two points on the ground free (no tree, no rock)?
   */
  using Path = std::function<bool(glm::vec3 from, glm::vec3 to)>;

  enum class Activity {
    kAway,      // not in the world (not drawn, not in the way)
    kResting,   // busy at a spot
    kWalking,   // to the next spot
    kWatching,  // the bear is close: it looks at it and does not move
    kFleeing    // the bear is too close: it runs away
  };

  /**
   * What makes a squirrel a squirrel and a badger a badger
   */
  struct Habits {
    float walk_speed = 1.0f, flee_speed = 3.0f;
    float home_radius = 6.0f;  // how far it goes from its den
    // It watches the bear within the wary distance, runs away from it within
    // the shy distance until the bear is further away than the safe distance
    // (from where it still watches the bear: closer than the wary distance)
    float wary_distance = 12.0f, shy_distance = 6.0f, safe_distance = 10.0f;
    float stride_length = 0.5f;  // distance per step cycle when it walks
    float turn_rate = 4.0f;      // radians per second
    float rest_min = 2.0f, rest_max = 6.0f;  // seconds at a spot
    float max_slope = 0.9f;    // it does not go where the ground is steeper
    float head_height = 0.3f;  // of its eyes above the ground
  };

  /**
   * @param path nullptr: nothing is ever in its way
   */
  Roamer(const Habits& habits, Ground ground, Path path = nullptr);

  /**
   * It is in the world from now on, at its den
   * @param seed What it does is the same for the same seed
   * @return false if it cannot stand there (it stays away)
   */
  bool Settle(glm::vec2 den, std::uint32_t seed);
  /**
   * Gone at once (Wildlife only lets it leave where nobody sees it)
   */
  void Leave();
  /**
   * Where the head of the bear is (it reacts in the next update)
   */
  void Watch(glm::vec3 bear);
  void Update(float time_delta);
  /**
   * Away, as at the start (Wildlife settles it again)
   */
  void Reset() override;

  bool IsVisible() const override { return activity_ != Activity::kAway; }
  Activity GetActivity() const { return activity_; }
  /**
   * Seconds since the activity changed
   */
  float GetActivityTime() const { return activity_time_; }
  /**
   * On the ground under its middle
   */
  glm::vec3 GetPosition() const { return position_; }
  glm::vec3 GetDirection() const {
    return glm::vec3(std::sin(yaw_), 0.0f, std::cos(yaw_));
  }
  glm::vec2 GetDen() const { return den_; }
  const Habits& GetHabits() const { return habits_; }

  /**
   * Model matrices of the parts of its model (with the scale)
   */
  virtual std::vector<glm::mat4> GetPose() const = 0;

 protected:
  /**
   * What only this kind of animal does (after everything else was updated)
   */
  virtual void Animate(float /*time_delta*/) {}
  float Uniform(float from, float to);

  // For the poses
  float GetYaw() const { return yaw_; }
  float GetTime() const { return time_; }
  float GetGaitCycle() const;  // radians, one turn per step cycle
  float GetStride() const { return stride_; }  // 0 standing to 1 moving
  float GetRun() const { return run_; }        // 0 to 1: running away
  float GetAlert() const { return alert_; }    // 0 to 1: watching the bear
  float GetHeadYaw() const { return head_yaw_; }
  float GetHeadPitch() const { return head_pitch_; }
  /**
   * How many spots it has been busy at (it does not do the same at every one)
   */
  int GetRestCount() const { return rest_count_; }

 private:
  enum class Step { kMoving, kArrived, kBlocked };

  void SetActivity(Activity next);
  void Rest();
  /**
   * Walks towards the target
   */
  Step Walk(float time_delta, float speed);
  void TurnTo(float wanted_yaw, float time_delta);
  /**
   * Ground all the way that is not too steep, and nothing in the way
   */
  bool CanGo(glm::vec2 from, glm::vec2 to) const;
  /**
   * The next spot: around the den (back towards it if it is far away)
   */
  bool ChooseTarget();
  /**
   * Away from the bear (a bit to the side if straight away is not possible)
   */
  bool ChooseEscape();

  Habits habits_;
  Ground ground_;
  Path path_;
  std::mt19937 random_;

  Activity activity_ = Activity::kAway;
  float activity_time_ = 0.0f;
  glm::vec2 den_ = glm::vec2(0.0f);
  glm::vec3 position_ = glm::vec3(0.0f);
  float ground_height_ = 0.0f;  // under it (its height follows smoothly)
  float yaw_ = 0.0f;            // 0: looking along +z
  glm::vec2 target_ = glm::vec2(0.0f);
  bool has_target_ = false;
  glm::vec3 bear_ = glm::vec3(1e9f);
  float rest_time_ = 0.0f;
  int rest_count_ = 0;
  float gait_phase_ = 0.0f;  // steps (1 per stride)
  float stride_ = 0.0f, run_ = 0.0f, alert_ = 0.0f;
  float head_yaw_ = 0.0f, head_pitch_ = 0.0f;
  float time_ = 0.0f;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_ROAMER_HPP_
