#ifndef BIBO_SCENE_TRAILGUIDE_HPP_
#define BIBO_SCENE_TRAILGUIDE_HPP_
#include <glm/glm.hpp>
#include <vector>

namespace bibo {
namespace scene {
/**
 * How far the bear came along a foot path, and where someone is who leads it
 * the way: always a bit ahead of the bear. The bear may leave the path and take
 * a short cut, but it does not lose the way it already has behind it.
 */
class TrailGuide {
 public:
  // The bear is on its way this close to the path (or closer)
  static constexpr float kReach = 14.0f;

  TrailGuide() = default;
  /**
   * @param points Along the path, about 1 apart (at least 2)
   */
  explicit TrailGuide(const std::vector<glm::vec3>& points);

  /**
   * Back to the beginning of the path
   */
  void Reset() { along_ = 0.0f; }
  /**
   * @param bear Where the bear is now (x, z)
   */
  void Update(glm::vec2 bear);

  float GetLength() const { return ends_.empty() ? 0.0f : ends_.back(); }
  /**
   * @return How far along the path the bear came
   */
  float GetAlong() const { return along_; }
  /**
   * @return 0 at the beginning to 1 at the end of the path
   */
  float GetProgress() const;
  /**
   * @return The point of the path this far from its beginning, moved to its
   * right side by the offset
   */
  glm::vec2 PointAt(float along, float offset = 0.0f) const;

 private:
  std::vector<glm::vec2> points_;
  std::vector<float> ends_;  // how far every point is from the beginning
  float along_ = 0.0f;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_TRAILGUIDE_HPP_
