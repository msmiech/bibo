#ifndef BIBO_SCENE_SQUIRREL_HPP_
#define BIBO_SCENE_SQUIRREL_HPP_
#include <glm/glm.hpp>
#include <vector>

#include "IdleMotion.hpp"
#include "Roamer.hpp"

namespace bibo {
namespace scene {
/**
 * A red squirrel of the forest (Roamer): it hops from spot to spot around its
 * den. At one spot it sits up on its haunches, turns a hazelnut in its paws and
 * nibbles at it, or washes its face; at the next it searches the ground with
 * its nose and scratches in the leaves. When the bear comes closer it freezes,
 * sits up, looks at it and flicks its tail; when the bear comes too close it
 * bounds away in curves, its tail streaming behind it, and up the next tree if
 * there is one. There it clings to the side away from the bear until the bear
 * is gone. The bear walks through it (it is too small and too quick to be in
 * the way). Only the behavior, the scene draws it (FurryRenderer with the
 * SquirrelModel).
 */
class Squirrel : public Roamer {
 public:
  // Size of the model (SquirrelModel) in the world
  static constexpr float kScale = 1.5f;

  static Habits MakeHabits();

  explicit Squirrel(Ground ground, Path path = nullptr, Trees trees = nullptr);

  /**
   * @return 0 on all fours, 1 upright on its haunches
   */
  float GetUpright() const { return upright_; }
  /**
   * @return true while it sits up and nibbles (or washes its face in between)
   */
  bool IsNibbling() const;
  /**
   * @return true while it holds a nut
   */
  bool HasNut() const { return nut_ > 0.5f; }
  glm::vec3 GetColliderCenter() const override;
  float GetColliderRadius() const override;
  /**
   * Model matrices of the parts of the SquirrelModel (with the scale), indexed
   * by SquirrelModel::Part
   */
  std::vector<glm::mat4> GetPose() const override;

 protected:
  void Animate(float time_delta) override;

 private:
  float upright_ = 0.0f;
  float nibble_ = 0.0f;  // 0 to 1: it holds something in its paws
  float bite_ = 0.0f;    // 0 to 1: ... at its mouth
  float wash_ = 0.0f;    // 0 to 1: the paws rub its face
  float search_ = 0.0f;  // 0 to 1: the nose is on the ground
  float dig_ = 0.0f;     // 0 to 1: the front paws scratch the ground
  float nut_ = 0.0f;     // size of the nut
  // The tail swings after the body: to the side in turns, up and down
  Spring tail_side_{9.0f}, tail_lift_{11.0f};
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_SQUIRREL_HPP_
