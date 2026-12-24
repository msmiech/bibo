#ifndef BIBO_SCENE_BEAVER_HPP_
#define BIBO_SCENE_BEAVER_HPP_
#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <random>
#include <vector>

#include "Actor.hpp"
#include "TalkPartner.hpp"

namespace bibo {
namespace scene {
/**
 * Bober, the beaver at the start of the race track, who offers the race to the
 * bear (RaceQuest). It sits upright at the side of the track, turns to the bear
 * when it comes close, waves at it and looks at it. While it talks its mouth
 * moves with every sound it makes, it nods and gestures with its arms (they are
 * spread, point somewhere or lie on its heart); between the conversations it
 * gnaws at a stick, scratches its ear and slaps its tail on the ground every
 * now and then. Only the behavior, the scene draws it (FurryRenderer with
 * the BeaverModel).
 */
class Beaver : public Animal, public TalkPartner {
 public:
  // Size of the model (BeaverModel) in the world
  static constexpr float kScale = 2.3f;
  // It notices the bear within this distance and turns to it
  static constexpr float kAttentionDistance = 14.0f;

  /**
   * @param position On the ground
   * @param direction Where it looks when the bear is not close (horizontal)
   */
  Beaver(glm::vec3 position, glm::vec3 direction, std::uint32_t seed = 4242u);

  /**
   * @param bear Where the head of the bear is (it turns to it when the bear is
   * close, its head and eyes look there)
   */
  void Update(float time_delta, glm::vec3 bear);
  /**
   * Back to how it was at the start
   */
  void Reset() override;
  /**
   * Talking (the dialog is open): it gestures with its arms and does not nibble
   */
  void SetTalking(bool talking) override;
  /**
   * One sound while talking: the mouth opens and closes, the head nods
   */
  void Speak() override;
  /**
   * Happy: it hops, raises its arms and slaps its tail on the ground
   */
  void Cheer() override;

  glm::vec3 GetPosition() const override { return position_; }
  /**
   * Where the exclamation mark floats (above its head), it bobs up and down
   */
  glm::vec3 GetMarkerPosition() const override;
  /**
   * The marker turns slowly around the vertical axis
   */
  glm::quat GetMarkerRotation() const override;
  /**
   * Its collision sphere (the bear cannot walk through it)
   */
  glm::vec3 GetColliderCenter() const override;
  float GetColliderRadius() const override;
  /**
   * The point the camera looks at in a conversation (its face)
   */
  glm::vec3 GetHeadPosition() const override;
  /**
   * Between its eyes (world space), e.g. for the bear to look at
   */
  glm::vec3 GetFacePosition() const override;
  /**
   * @return 0 (closed) to 1 (wide open)
   */
  float GetMouthOpen() const { return mouth_; }
  bool IsTalking() const { return talking_; }
  /**
   * @return true while it waves at the bear (when the bear comes close)
   */
  bool IsWaving() const { return wave_time_ >= 0.0f; }
  /**
   * @return true while it gnaws at its stick
   */
  bool IsNibbling() const { return nibble_time_ >= 0.0f; }

  /**
   * Model matrices of the parts of the BeaverModel (with the scale), indexed by
   * BeaverModel::Part
   */
  std::vector<glm::mat4> GetPose() const;

 private:
  struct Hand {
    glm::vec3 position;  // of the wrist, in the space of the chest at rest
    float pitch = 0.0f;  // the fingers up (radians)
    float turn = 0.0f;   // ... and to the middle
  };
  /**
   * What it does with a hand: its gestures while it talks, and everything else
   * @param side 0: the left one, 1: the right one (mirrored)
   */
  Hand Gesture(int side) const;
  Hand GetHand(int side) const;

  glm::vec3 home_;
  glm::vec3 home_direction_;
  std::uint32_t seed_;
  std::mt19937 random_;

  glm::vec3 position_;
  float yaw_ = 0.0f;
  float head_yaw_ = 0.0f, head_pitch_ = 0.0f;
  float eye_yaw_ = 0.0f, eye_pitch_ = 0.0f;  // relative to the head
  float time_ = 0.0f;
  bool talking_ = false;
  float talk_blend_ = 0.0f;  // 0 to 1: blends the gestures in and out
  float mouth_ = 0.0f;
  // since the last sound started, -1 if the mouth is closed
  float mouth_time_ = -1.0f;
  float nod_ = 0.0f;
  float nibble_time_ = -1.0f, next_nibble_ = 3.0f;
  float scratch_time_ = -1.0f;
  int nibbles_ = 0;
  float cheer_time_ = -1.0f;
  float slap_time_ = -1.0f, next_slap_ = 8.0f;
  float wave_time_ = -1.0f;  // waves at the bear when it comes close
  bool attentive_ = false;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_BEAVER_HPP_
