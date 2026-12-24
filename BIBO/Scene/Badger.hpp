#ifndef BIBO_SCENE_BADGER_HPP_
#define BIBO_SCENE_BADGER_HPP_
#include <glm/glm.hpp>
#include <vector>

#include "Roamer.hpp"

namespace bibo {
namespace scene {
/**
 * A European badger (Roamer): it trundles from spot to spot around its sett
 * with its nose close to the ground. At most spots it digs for something to eat
 * with its front paws, so that the earth flies, and sniffs in the hole; at the
 * others it lifts its nose into the wind or scratches itself behind the ear.
 * When the bear comes closer it lifts its head, looks at it and sniffs; when
 * the bear comes too close it gallops away, not very fast. The bear cannot walk
 * through it. Only the behavior, the scene draws it (FurryRenderer with the
 * BadgerModel).
 */
class Badger : public Roamer {
 public:
  // Size of the model (BadgerModel) in the world
  static constexpr float kScale = 2.0f;

  static Habits MakeHabits();

  explicit Badger(Ground ground, Path path = nullptr);

  /**
   * @return true while it digs at a spot
   */
  bool IsDigging() const {
    return GetActivity() == Activity::kResting && GetRestCount() % 3 != 2;
  }
  /**
   * @return true while it scratches itself with a hind leg
   */
  bool IsScratching() const;
  /**
   * A crumb of earth that its paws throw up behind it while it digs
   */
  struct Clod {
    glm::vec3 position;
    float size;  // radius
  };
  std::vector<Clod> GetClods() const;
  glm::vec3 GetColliderCenter() const override;
  float GetColliderRadius() const override;
  /**
   * Model matrices of the parts of the BadgerModel (with the scale), indexed
   * by BadgerModel::Part
   */
  std::vector<glm::mat4> GetPose() const override;

 protected:
  void Animate(float time_delta) override;

 private:
  float dig_ = 0.0f;      // 0 to 1: digging
  float sniff_ = 0.0f;    // 0 to 1: the nose is up in the wind
  float scratch_ = 0.0f;  // 0 to 1: a hind leg scratches the neck
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_BADGER_HPP_
