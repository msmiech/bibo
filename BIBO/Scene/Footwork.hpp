#ifndef BIBO_SCENE_FOOTWORK_HPP_
#define BIBO_SCENE_FOOTWORK_HPP_
#include <array>
#include <functional>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace bibo {
namespace scene {
/**
 * Where the four feet of an animal are while it walks, runs, turns and stands:
 * a foot stays where it was put down until it is its turn, then it swings in an
 * arc to where the body will need it next. So the feet do not slide, and each
 * one stands on the ground under it. Feet: front left, front right, hind left,
 * hind right. Everything in world space and world units.
 */
class Footwork {
 public:
  static constexpr int kFeet = 4;

  /**
   * The order and the length of the steps
   */
  struct Gait {
    // When in the cycle (0 to 1) each foot is put down
    std::array<float, kFeet> offsets = {0.0f, 0.5f, 0.5f, 0.0f};
    float duty = 0.6f;    // part of the cycle a foot is on the ground
    float stride = 1.0f;  // distance the animal goes in a cycle
    float lift = 0.1f;    // how high the feet are lifted
  };
  /**
   * Where the animal is (its origin on the ground) and how it is turned
   */
  struct Body {
    glm::vec3 position = glm::vec3(0.0f);
    glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
  };
  /**
   * @return The point of the ground (or the trunk of a tree) closest to a foot
   */
  using Surface = std::function<glm::vec3(glm::vec3 foot)>;

  /**
   * @param homes Where the feet are under the body when it stands (space of the
   * body)
   */
  explicit Footwork(const std::array<glm::vec3, kFeet>& homes);

  /**
   * All feet under the body at once (e.g. when the animal appears)
   */
  void Place(const Body& body, const Surface& surface);
  /**
   * @param velocity Of the body
   */
  void Update(float time_delta, const Body& body, glm::vec3 velocity,
              const Gait& gait, const Surface& surface);

  /**
   * Where a foot is (in the air while it steps)
   */
  glm::vec3 GetFoot(int foot) const { return feet_[foot].position; }
  /**
   * The point of the ground under a foot
   */
  glm::vec3 GetGround(int foot) const { return feet_[foot].ground; }
  /**
   * How far a foot is in its step: 0 (just lifted) to 1 (about to be put down),
   * -1 while it stands
   */
  float GetSwing(int foot) const { return feet_[foot].swing; }
  /**
   * The cycle of the gait (0 to 1), it only goes on while the animal moves
   */
  float GetPhase() const { return phase_; }

 private:
  struct Foot {
    glm::vec3 position = glm::vec3(0.0f), ground = glm::vec3(0.0f);
    glm::vec3 from = glm::vec3(0.0f);  // where it was lifted
    float lifted = 0.0f;               // ... and when in the cycle
    float swing = -1.0f;
  };

  void Lift(Foot& foot, float when);
  void Swing(Foot& foot, glm::vec3 landing, float height, glm::vec3 up,
             const Surface& surface);
  void Stand(Foot& foot, glm::vec3 at, const Surface& surface);

  std::array<glm::vec3, kFeet> homes_;
  std::array<Foot, kFeet> feet_;
  float phase_ = 0.0f;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_FOOTWORK_HPP_
