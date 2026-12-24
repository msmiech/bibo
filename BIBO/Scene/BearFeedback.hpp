#ifndef BIBO_SCENE_BEARFEEDBACK_HPP_
#define BIBO_SCENE_BEARFEEDBACK_HPP_
#include <functional>
#include <glm/glm.hpp>
#include <vector>

#include "Effects.hpp"
#include "Happening.hpp"

namespace bibo {
namespace scene {
/**
 * What the player feels of the bear: it watches how the bear moves and answers
 * with particles and sounds: puffs under its paws when it runs, a jump and a
 * landing (the harder, the more dust), spray and strokes in the water, stars
 * around its head after it was knocked over. Only looks at the bear, it never
 * changes how it moves.
 */
class BearFeedback {
 public:
  /**
   * The bear in this frame
   */
  struct State {
    glm::vec3 paws = glm::vec3(0.0f);  // on the ground, between its paws
    glm::vec3 head = glm::vec3(0.0f);
    glm::vec3 velocity = glm::vec3(0.0f);
    bool airborne = false;
    bool swimming = false;
    bool knocked_over = false;  // tumbling or getting up
    float water_depth = -1.0f;  // of the paws (negative: above the water)
  };
  /**
   * @return The color of what lies on the ground at a point (earth, snow, sand)
   */
  using GroundColor = std::function<glm::vec3(glm::vec3 position)>;

  // A step is heard and seen after this distance, faster than this
  static constexpr float kStride = 2.8f, kMinStepSpeed = 2.0f;
  // A landing is felt from this falling speed on, the hardest one is this fast
  // (m/s)
  static constexpr float kMinLandingSpeed = 6.0f, kHardLandingSpeed = 26.0f;
  // Seconds between two strokes of the swimming bear
  static constexpr float kStrokeTime = 0.75f;

  explicit BearFeedback(GroundColor ground_color = {})
      : ground_color_(std::move(ground_color)) {}

  void Update(float time_delta, const State& state, Effects& effects,
              std::vector<Happening>& happenings);
  /**
   * The bear was put somewhere else (e.g. the game was restarted)
   */
  void Reset();

 private:
  glm::vec3 ColorAt(glm::vec3 position) const;

  GroundColor ground_color_;
  bool started_ = false;  // last_ is the frame before
  State last_;
  float air_time_ = 0.0f;
  float fall_speed_ = 0.0f;  // the fastest since it left the ground
  float walked_ = 0.0f;      // since the last step
  float stroke_time_ = 0.0f;
  float star_time_ = 0.0f, star_angle_ = 0.0f;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_BEARFEEDBACK_HPP_
