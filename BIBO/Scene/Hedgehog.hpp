#ifndef BIBO_SCENE_HEDGEHOG_HPP_
#define BIBO_SCENE_HEDGEHOG_HPP_
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <glm/glm.hpp>
#include <random>
#include <vector>

#include "Actor.hpp"
#include "Footwork.hpp"

namespace bibo {
namespace world {
class WorldGenerator;
}

namespace scene {
/**
 * A large hedgehog that strolls around its home on the track: it walks to a
 * spot nearby, sniffs around for a while (its nose on the ground or up in the
 * wind, sometimes it shakes itself) and walks on. When the bear comes close it
 * scurries away from it, earlier when the bear runs. If that does not help, or
 * after the bear ran into it, it curls up into a ball of spines, waits, peeks
 * out and only goes on when the bear is gone. The bear is knocked over when it
 * runs into one (an obstacle). Only the behavior, the scene draws it
 * (HedgehogRenderer) and moves its collision sphere.
 */
class Hedgehog : public Animal {
 public:
  /**
   * Can a hedgehog stand at a point of the ground plane?
   * @param height The height of the ground there
   */
  using Ground = std::function<bool(glm::vec2 position, float& height)>;
  /**
   * The floor of the race track (not too close to its walls, not in the water)
   * @param generator Must stay alive as long as the function is used
   */
  static Ground TrackFloor(const world::WorldGenerator& generator);
  /**
   * Does a hedgehog stop at a point of the ground plane? (It may walk across
   * others.)
   */
  using RestingPlace = std::function<bool(glm::vec2 position)>;
  /**
   * Beside the trail of the race track, so that the runners have a clear line
   * @param generator Must stay alive as long as the function is used
   */
  static RestingPlace BesideTrail(const world::WorldGenerator& generator);
  /**
   * How the hedgehogs of the track start (every one looks somewhere else and
   * does something else)
   */
  static glm::vec2 StartDirection(int index) {
    return glm::vec2(std::sin(2.4f * index), std::cos(2.4f * index));
  }
  static std::uint32_t SeedOf(int index) {
    return 1000u + static_cast<std::uint32_t>(index);
  }

  // Size of the model (HedgehogModel) in the world
  static constexpr float kScale = 2.3f;
  static constexpr float kWalkSpeed = 1.1f;
  // How far it goes from its home
  static constexpr float kHomeRadius = 4.5f;
  // It scurries away from the bear when it comes this close, this much faster
  // than it walks
  static constexpr float kShyDistance = 4.0f, kScurryFactor = 1.8f;
  // It curls up when the bear comes this close
  static constexpr float kCurlDistance = 2.2f;

  /**
   * @param home Where it lives (it starts there, looking along startDirection)
   * @param rests_at Where it stops (empty: everywhere on its ground)
   */
  Hedgehog(glm::vec2 home, glm::vec2 start_direction, std::uint32_t seed,
           Ground ground, RestingPlace rests_at = {});

  void Update(float time_delta);
  /**
   * Back home, as at the start
   */
  void Reset() override;
  /**
   * The bear ran into it: it hops up in surprise
   */
  void Startle() override;
  /**
   * Where the bear is: when it comes close, the hedgehog scurries away from it
   * (in the next update)
   */
  void Watch(glm::vec3 bear);

  /**
   * On the ground under the middle of the hedgehog
   */
  glm::vec3 GetPosition() const { return position_; }
  /**
   * Its collision sphere (around the round body, without the spines)
   */
  glm::vec3 GetColliderCenter() const override;
  float GetColliderRadius() const override;
  bool IsWalking() const { return walking_; }
  bool IsScurrying() const { return scurrying_; }
  bool IsCurledUp() const { return curl_time_ >= 0.0f; }
  /**
   * How far it is curled up right now (0 to 1)
   */
  float GetCurl() const { return curl_; }

  /**
   * What is drawn
   */
  struct Pose {
    std::vector<glm::mat4> parts;  // indexed by HedgehogModel::Part
    // front left, front right, hind left, hind right: on the ground (or in the
    // air while they step)
    std::array<glm::vec3, 4> feet;
    float bristle = 0.0f;  // 0 to 1: the spines stand up (startled)
  };
  Pose GetPose() const;

 private:
  void ChooseTarget();
  bool CanRestAt(glm::vec2 position) const {
    return !rests_at_ || rests_at_(position);
  }
  /**
   * Away from the bear
   * @return false if there is no way
   */
  bool Scurry(glm::vec2 from_bear);
  void CurlUp();
  void Stop(float wait);
  void Walk(float time_delta);
  /**
   * How it reacts to the bear
   */
  void React(float time_delta);
  float GetHop() const;  // how high it is in the air

  glm::vec2 home_, start_heading_;
  Ground ground_;
  RestingPlace rests_at_;
  std::uint32_t seed_;
  std::mt19937 random_;

  glm::vec3 position_;
  float yaw_ = 0.0f;  // 0: looking along +z
  glm::vec2 target_;
  glm::vec2 rested_at_;  // where it stopped last
  bool walking_ = false;
  bool scurrying_ = false;  // away from the bear
  glm::vec3 bear_ = glm::vec3(1e9f), last_bear_ = glm::vec3(1e9f);
  float haste_ = 0.0f;      // 0 to 1: how fast the bear runs around
  float wait_time_ = 0.0f;  // sniffing before it walks on
  int rests_ = 0;
  Footwork feet_;
  float speed_ = 0.0f, turn_ = 0.0f;
  float curl_time_ = -1.0f;  // since it curled up, -1 if it is not
  float curl_ = 0.0f, peek_ = 0.0f;
  float head_yaw_ = 0.0f, head_pitch_ = 0.0f, alert_ = 0.0f;
  float stride_ = 0.0f;  // 0 standing, 1 walking (blends the steps in and out)
  float time_ = 0.0f;
  float hop_time_ = -1.0f;  // since it was startled, -1 if it is not hopping
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_HEDGEHOG_HPP_
