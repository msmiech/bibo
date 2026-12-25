#ifndef BIBO_SCENE_WHALE_HPP_
#define BIBO_SCENE_WHALE_HPP_
#include <functional>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <utility>
#include <vector>

#include "TalkPartner.hpp"

namespace bibo {
namespace scene {
/**
 * The whale that was washed ashore in the bay: it lies on the sand with its
 * nose to the land and its tail in the water, breathes and blows a little. The
 * bear pushes it by its nose back into the sea: it moves a bit with every wave
 * that lifts it, the farther the easier. Afloat it drifts out, turns around,
 * swims away and dives with its flukes up. Only the behavior, the scene draws
 * it (CreatureModel::kWhale); the bear cannot walk through it (GetColliders).
 */
class Whale : public TalkPartner {
 public:
  enum class Activity {
    kAway,
    kStranded,
    kSwimming  // it was pushed back into the sea
  };
  /**
   * The height of the ground (above the water or under it), and of the surface
   * of the water
   */
  using Height = std::function<float(glm::vec2 position)>;
  struct Sphere {
    glm::vec3 center;
    float radius;
  };

  // Size of the model (2 long) in the world
  static constexpr float kScale = 6.2f;
  // It has to be pushed this far, then it is afloat
  static constexpr float kPushDistance = 9.0f;
  // How fast it moves on the crest of a wave (m/s), at the beginning
  static constexpr float kPushSpeed = 1.0f;
  // The waves come this often (seconds)
  static constexpr float kWaveTime = 3.4f;
  // The time from when it is afloat until it is gone
  static constexpr float kFarewellTime = 16.0f;

  Whale(Height ground, Height water)
      : ground_(std::move(ground)), water_(std::move(water)) {}

  /**
   * It lies on the beach from now on
   * @param nose Where the tip of its nose is
   * @param to_sea Direction from its nose to its tail (length 1)
   */
  void Strand(glm::vec2 nose, glm::vec2 to_sea);
  /**
   * It is not there
   */
  void Leave();
  /**
   * @param pushed The bear pushes it towards the sea in this frame
   */
  void Update(float time_delta, bool pushed);

  /**
   * @param reach How far its body reaches from its center
   * @return true if someone at the position touches the front of its head
   */
  bool IsAtNose(glm::vec3 position, float reach) const;

  Activity GetActivity() const { return activity_; }
  bool IsVisible() const { return activity_ != Activity::kAway; }
  /**
   * @return How far it was pushed (0 to 1), 1 when it is afloat
   */
  float GetProgress() const { return pushed_distance_ / kPushDistance; }
  /**
   * @return true if it moved in the last update because it was pushed
   */
  bool IsMoving() const { return speed_ > 0.05f; }
  /**
   * @return Direction towards the sea (length 1)
   */
  glm::vec2 GetToSea() const { return to_sea_; }
  glm::vec3 GetNose() const { return PointOf(glm::vec3(0.0f, 0.0f, 1.0f)); }
  /**
   * The hole that it blows out of, on the top of its head
   */
  glm::vec3 GetBlowHole() const {
    return PointOf(glm::vec3(0.0f, 0.24f, 0.62f));
  }
  /**
   * @return How strongly it blows now (0: not at all, 1: at sea)
   */
  float GetBlow() const;
  /**
   * @return true once for every time it starts to blow
   */
  bool TakeBlow() { return std::exchange(blew_, false); }

  // Where the model is drawn: its middle, and how far the tail bends (radians)
  glm::vec3 GetCenter() const { return center_; }
  glm::quat GetRotation() const { return rotation_; }
  float GetTailBend() const { return tail_bend_; }
  /**
   * Spheres along its body
   */
  std::vector<Sphere> GetColliders() const;

  // TalkPartner: nobody talks to it, but it is marked while it has to be pushed
  glm::vec3 GetPosition() const override { return GetNose(); }
  glm::vec3 GetFacePosition() const override {
    return PointOf(glm::vec3(0.0f, 0.05f, 0.75f));
  }
  glm::vec3 GetMarkerPosition() const override;
  glm::quat GetMarkerRotation() const override;
  float GetMarkerScale() const override { return 1.5f; }

 private:
  // A point of the model (2 long, +z is ahead) in the world
  glm::vec3 PointOf(glm::vec3 point) const {
    return center_ + rotation_ * (kScale * point);
  }
  /**
   * Lies on the ground or floats, whatever is higher, under its head and under
   * its belly
   */
  void Lie(float time_delta);
  void Swim(float time_delta);

  Height ground_, water_;
  Activity activity_ = Activity::kAway;
  float time_ = 0.0f, activity_time_ = 0.0f;
  glm::vec2 to_sea_ = glm::vec2(0.0f, 1.0f);
  glm::vec2 middle_ = glm::vec2(0.0f);  // of its body, on the ground plane
  float pushed_distance_ = 0.0f, speed_ = 0.0f;
  float yaw_ = 0.0f, pitch_ = 0.0f, roll_ = 0.0f;
  glm::vec3 center_ = glm::vec3(0.0f);
  glm::quat rotation_ = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
  float tail_bend_ = 0.0f;
  float blow_time_ = -1.0f;  // since it started to blow, -1: it does not
  float next_blow_ = 0.0f;
  bool blew_ = false;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_WHALE_HPP_
