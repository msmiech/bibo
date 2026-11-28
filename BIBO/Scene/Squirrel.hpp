#ifndef BIBO_SCENE_SQUIRREL_HPP_
#define BIBO_SCENE_SQUIRREL_HPP_
#include <glm/glm.hpp>
#include <vector>

#include "Roamer.hpp"

namespace bibo {
namespace scene {
/**
 * A red squirrel of the forest (Roamer): it hops from spot to spot around its
 * den. At one spot it sits up on its haunches and nibbles at something it holds
 * in its paws, at the next it searches the ground with its nose. When the bear
 * comes closer it sits up, looks at it and flicks its tail; when the bear comes
 * too close it bounds away, its tail streaming behind it. The bear walks
 * through it (it is too small and too quick to be in the way). Only the
 * behavior, the scene draws it (FurryRenderer with the SquirrelModel).
 */
class Squirrel : public Roamer {
 public:
  // Size of the model (SquirrelModel) in the world
  static constexpr float kScale = 1.5f;

  static Habits MakeHabits();

  explicit Squirrel(Ground ground, Path path = nullptr);

  /**
   * @return 0 on all fours, 1 upright on its haunches
   */
  float GetUpright() const { return upright_; }
  /**
   * @return true while it sits up and nibbles
   */
  bool IsNibbling() const;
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
  float nibble_ = 0.0f;  // 0 to 1: the paws are at its mouth
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_SQUIRREL_HPP_
