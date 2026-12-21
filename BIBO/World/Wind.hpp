#ifndef BIBO_WORLD_WIND_HPP_
#define BIBO_WORLD_WIND_HPP_
#include <cmath>
#include <glm/glm.hpp>

namespace bibo {
namespace world {
/**
 * The wind over the island: it always blows in the same direction, in gusts
 */
class Wind {
 public:
  /**
   * @param direction In the ground plane (x, z), normalized
   * @param strength Without the gusts, which make it 0.4 to 1.1 times as strong
   */
  Wind(glm::vec2 direction, float strength)
      : direction_(direction), strength_(strength) {}

  void Update(float time_delta) {
    time_ += time_delta;
    drift_ += direction_ * GetStrength() * time_delta;
  }

  glm::vec2 GetDirection() const { return direction_; }
  /**
   * @return How strong it blows right now
   */
  float GetStrength() const {
    return strength_ * (0.75f + 0.25f * std::sin(time_ * 0.13f) +
                        0.1f * std::sin(time_ * 0.71f));
  }
  /**
   * @return How far (x, z) it has carried something light since the start. Not
   * the strength multiplied by the time: every gust would move the whole way
   * since the start.
   */
  glm::vec2 GetDrift() const { return drift_; }

 private:
  glm::vec2 direction_;
  float strength_;
  float time_ = 0.0f;
  glm::vec2 drift_ = glm::vec2(0.0f);
};
}  // namespace world
}  // namespace bibo

#endif  // BIBO_WORLD_WIND_HPP_
