#ifndef BIBO_SCENE_SEAGULL_HPP_
#define BIBO_SCENE_SEAGULL_HPP_
#include <cmath>
#include <cstdint>
#include <functional>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <random>
#include <vector>

#include "Actor.hpp"
#include "CreatureMeshes.hpp"

namespace bibo {
namespace scene {
/**
 * A seagull of the shore: it stands at its spot next to the water and walks a
 * few steps every now and then. After a while, or when the bear comes close, it
 * takes off, climbs and circles above its spot, gliding with a few beats of
 * its wings in between; later it comes down again and lands where it stood (not
 * while the bear is there). It is only in the world while the bear is around
 * (Wildlife settles it at a spot and lets it leave again). Only the behavior,
 * the scene draws its parts (CreatureRenderer).
 */
class Seagull : public Animal {
 public:
  /**
   * Can a gull stand at a point of the ground plane?
   * @param height The height of the ground there
   */
  using Ground = std::function<bool(glm::vec2 position, float& height)>;
  /**
   * The height of what is under a gull in the air: the land or the water
   */
  using Surface = std::function<float(glm::vec2 position)>;

  enum class Activity {
    kAway,       // not in the world
    kStanding,   // at its spot
    kWalking,    // a few steps
    kTakingOff,  // climbing to where it circles
    kFlying,     // circling above its spot
    kLanding     // coming down to its spot
  };

  /**
   * A part of the gull where it is drawn
   */
  struct Part {
    CreatureModel model;
    glm::vec3 position;  // of the origin of the model
    glm::quat rotation;
    float scale;
  };

  // Size of the models in the world
  static constexpr float kScale = 1.5f;
  // It takes off when the bear comes this close, and does not land while the
  // bear is this close to its spot
  static constexpr float kShyDistance = 9.0f, kLandDistance = 16.0f;
  static constexpr float kFlightSpeed = 8.0f, kWalkSpeed = 0.7f;
  // How high above the ground or the water it circles
  static constexpr float kMinAltitude = 8.0f, kMaxAltitude = 15.0f;

  Seagull(Ground ground, Surface surface);

  /**
   * It is in the world from now on: standing at the spot, or circling above it
   * @param seed What it does is the same for the same seed
   * @return false if it cannot stand there (it stays away)
   */
  bool Settle(glm::vec2 spot, std::uint32_t seed);
  /**
   * Gone at once (Wildlife only lets it leave where nobody sees it)
   */
  void Leave();
  /**
   * Where the bear is (it reacts in the next update)
   */
  void Watch(glm::vec3 bear);
  void Update(float time_delta);
  /**
   * Away, as at the start (Wildlife settles it again)
   */
  void Reset() override;

  bool IsVisible() const override { return activity_ != Activity::kAway; }
  Activity GetActivity() const { return activity_; }
  float GetActivityTime() const { return activity_time_; }
  /**
   * @return true while it is in the air (its wings are spread)
   */
  bool IsAirborne() const {
    return activity_ == Activity::kTakingOff ||
           activity_ == Activity::kFlying || activity_ == Activity::kLanding;
  }
  /**
   * The middle of its body
   */
  glm::vec3 GetPosition() const { return position_; }
  glm::vec3 GetDirection() const {
    return glm::vec3(std::sin(yaw_), 0.0f, std::cos(yaw_));
  }
  /**
   * Where it stands (on the ground)
   */
  glm::vec3 GetSpot() const { return spot_; }
  /**
   * @return 0 gliding to 1 beating its wings
   */
  float GetFlapping() const { return flap_; }
  glm::vec3 GetColliderCenter() const override { return position_; }
  float GetColliderRadius() const override { return 0.2f * kScale; }

  /**
   * What is drawn: the body, on the ground the legs and the folded wings, in
   * the air the four parts of the spread wings
   */
  std::vector<Part> GetParts() const;

 private:
  float Uniform(float from, float to);
  void SetActivity(Activity next);
  void Stand();
  void TakeOff();
  /**
   * Flies towards a point: turns to it and climbs or sinks to its height (not
   * faster than a gull can)
   */
  void FlyTowards(glm::vec3 target, float speed, float turn_rate,
                  float time_delta);
  /**
   * Where it flies to while it circles: a point ahead of it on the circle
   */
  glm::vec3 CirclePoint() const;

  Ground ground_;
  Surface surface_;
  std::mt19937 random_;

  Activity activity_ = Activity::kAway;
  float activity_time_ = 0.0f;
  glm::vec3 spot_ = glm::vec3(0.0f);  // where it stands (on the ground)
  glm::vec3 position_ = glm::vec3(0.0f);
  float yaw_ = 0.0f;  // 0: looking along +z
  float pitch_ = 0.0f, bank_ = 0.0f;
  float speed_ = 0.0f, climb_ = 0.0f;
  glm::vec3 bear_ = glm::vec3(1e9f);
  glm::vec2 walk_target_ = glm::vec2(0.0f);
  float next_change_ = 0.0f;  // when it does something else by itself
  float next_walk_ = 0.0f;
  // The circle above its spot
  float circle_radius_ = 10.0f, altitude_ = 10.0f, circle_direction_ = 1.0f;
  float flap_ = 0.0f, flap_phase_ = 0.0f;
  float time_ = 0.0f;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_SEAGULL_HPP_
