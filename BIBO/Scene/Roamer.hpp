#ifndef BIBO_SCENE_ROAMER_HPP_
#define BIBO_SCENE_ROAMER_HPP_
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <random>
#include <utility>
#include <vector>

#include "Actor.hpp"
#include "Footwork.hpp"
#include "Quadruped.hpp"
#include "TrunkClimb.hpp"

namespace bibo {
namespace scene {
/**
 * A wild animal on four legs that roams around its den (the squirrels and the
 * badgers): it goes to a spot nearby, is busy there for a while (Squirrel and
 * Badger say with what) and goes on. When the bear comes closer it stops and
 * watches it, when the bear comes too close it runs away until it is safe, a
 * squirrel up the next tree. Everyone has its own temper, a bear that runs
 * scares them from further away, and they get used to one that keeps calm:
 * then they go on with what they do while it is close. It is only in the world
 * while the bear is around (Wildlife settles it at a den and lets it leave
 * again). Only the behavior, the scene draws it (FurryRenderer).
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
  /**
   * Finds a tree to climb close to a point, not behind the threat
   * @return false if there is none
   */
  using Trees =
      std::function<bool(glm::vec3 from, glm::vec3 threat, Trunk& trunk)>;

  enum class Activity {
    kAway,      // not in the world (not drawn, not in the way)
    kResting,   // busy at a spot
    kWalking,   // to the next spot
    kWatching,  // the bear is close: it looks at it and does not move
    kFleeing,   // the bear is too close: it runs away
    kClimbing   // up a tree, until the bear is gone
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
    Footwork::Gait walk, run;                // how it moves its feet
    float turn_rate = 4.0f;                  // radians per second
    float rest_min = 2.0f, rest_max = 6.0f;  // seconds at a spot
    float max_slope = 0.9f;    // it does not go where the ground is steeper
    float head_height = 0.3f;  // of its eyes above the ground
    float dodge = 0.0f;        // it runs away in curves this wide (radians)
  };

  /**
   * @param feet Where its feet are when it stands (Footwork)
   * @param path nullptr: nothing is ever in its way
   * @param trees nullptr: it does not climb
   */
  Roamer(const Habits& habits,
         const std::array<glm::vec3, Footwork::kFeet>& feet, Ground ground,
         Path path = nullptr, Trees trees = nullptr);

  /**
   * It is in the world from now on, at its den
   * @param seed What it does is the same for the same seed
   * @return false if it cannot stand there (it stays away)
   */
  bool Settle(glm::vec2 den, std::uint32_t seed);
  /**
   * It is in the world from now on like after Settle, but gathers around
   * something with others: it looks at it most of the time, only goes a few
   * steps and does not care about the bear, until Disperse
   * @param focus What it looks at (it may move)
   */
  bool Gather(glm::vec2 spot, glm::vec3 focus, std::uint32_t seed);
  void SetFocus(glm::vec3 focus) { focus_ = focus; }
  /**
   * It roams again and is afraid of the bear like the others
   */
  void Disperse() { gathered_ = false; }
  /**
   * Gone at once (Wildlife only lets it leave where nobody sees it)
   */
  void Leave();
  /**
   * Where the head of the bear is (it reacts in the next update)
   */
  void Watch(glm::vec3 bear);
  /**
   * Another one of its kind ran away from something close by: it stops and
   * looks there for a while
   */
  void Alarm(glm::vec3 from);
  /**
   * @return true once after it got frightened and ran away (it warns the
   * others)
   */
  bool TakeAlarm() { return std::exchange(alarmed_, false); }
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
   * @return How much it got used to the bear (0 to 1)
   */
  float GetTrust() const { return trust_; }
  /**
   * How close the bear may come right now before it runs away: depends on its
   * temper, how fast the bear is and how much it got used to it
   */
  float GetShyDistance() const;
  const Footwork& GetFootwork() const { return feet_; }

  /**
   * Model matrices of the parts of its model (with the scale)
   */
  virtual std::vector<glm::mat4> GetPose() const = 0;

 protected:
  /**
   * What only this kind of animal does (after everything else was updated)
   */
  virtual void Animate(float /*time_delta*/) {}

  // For the poses
  /**
   * Standing, walking or climbing where it is: the feet, the breathing and the
   * blinking are done, the rest is up to the animal
   */
  QuadrupedPose BasePose(float scale) const;
  float GetTime() const { return time_; }
  float GetGaitPhase() const { return feet_.GetPhase(); }  // 0 to 1
  float GetStride() const { return stride_; }      // 0 standing to 1 moving
  float GetRun() const { return run_; }            // 0 to 1: running away
  float GetAlert() const { return alert_; }        // 0 to 1: watching the bear
  float GetClimb() const { return climb_blend_; }  // 0 to 1: on a trunk
  float GetHeadYaw() const { return head_yaw_; }
  float GetHeadPitch() const { return head_pitch_; }
  float GetTurn() const { return turn_; }  // radians per second, to the left
  std::uint32_t GetSeed() const { return seed_; }
  /**
   * How many spots it has been busy at (it does not do the same at every one)
   */
  int GetRestCount() const { return rest_count_; }

 private:
  enum class Step { kMoving, kArrived, kBlocked };

  void SetActivity(Activity next);
  // How far it goes from its den
  float HomeRadius() const;
  void Rest();
  void Flee();
  /**
   * How fast the bear is, how much it got used to it
   */
  void Sense(float time_delta, float bear_distance);
  /**
   * Is the bear worth watching at this distance?
   */
  bool Notices(float bear_distance) const;
  Step RunAway(float time_delta);
  void Climb(float time_delta, float bear_distance);
  /**
   * The feet and the tilt of the body on the ground (or on the trunk)
   */
  void MoveBody(float time_delta, glm::vec3 last_position);
  glm::vec3 OntoGround(glm::vec3 point) const;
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
  Trees trees_;
  std::mt19937 random_;
  std::uint32_t seed_ = 0;
  float temper_ = 1.0f;  // above 1: more timid than others

  Activity activity_ = Activity::kAway;
  float activity_time_ = 0.0f;
  glm::vec2 den_ = glm::vec2(0.0f);
  glm::vec3 position_ = glm::vec3(0.0f);
  float ground_height_ = 0.0f;  // under it (its height follows smoothly)
  float yaw_ = 0.0f;            // 0: looking along +z
  glm::vec2 target_ = glm::vec2(0.0f);
  bool has_target_ = false;
  glm::vec3 bear_ = glm::vec3(1e9f), last_bear_ = glm::vec3(1e9f);
  float haste_ = 0.0f;  // 0 to 1: how fast the bear runs around
  float trust_ = 0.0f;
  glm::vec3 alarm_from_ = glm::vec3(0.0f);
  float alarm_time_ = 0.0f;  // seconds it still looks there
  bool alarmed_ = false;
  TrunkClimb trunk_;
  bool to_tree_ = false, tree_tried_ = false;
  // Onto the trunk and off it: where it is drawn beside its position
  glm::vec3 leap_ = glm::vec3(0.0f);
  float rest_time_ = 0.0f;
  int rest_count_ = 0;
  bool gathered_ = false;  // see Gather
  glm::vec3 focus_ = glm::vec3(0.0f);
  float gaze_time_ = 0.0f;  // seconds it looks at the focus
  Footwork feet_;
  glm::quat rotation_ = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
  float slope_ = 0.0f, lean_ = 0.0f;  // of the ground: ahead, to its side
  float speed_ = 0.0f, turn_ = 0.0f;
  float stride_ = 0.0f, run_ = 0.0f, alert_ = 0.0f, climb_blend_ = 0.0f;
  float head_yaw_ = 0.0f, head_pitch_ = 0.0f;
  float time_ = 0.0f;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_ROAMER_HPP_
