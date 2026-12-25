#ifndef BIBO_SCENE_RESTSPOT_HPP_
#define BIBO_SCENE_RESTSPOT_HPP_
#include <functional>
#include <glm/glm.hpp>
#include <vector>

#include "../World/WorldGenerator.hpp"

namespace bibo {
namespace scene {
/**
 * Where the bear rests behind the main menu: the camera looks at it from the
 * front and swings slowly to both sides, so nothing may grow between them (the
 * forest is dense, and the game can be saved anywhere)
 */
namespace rest {
// The camera is this far to the side of where the bear looks, swings this far
// (radians) and is this far away
inline constexpr float kViewAngle = 0.5f, kViewSwing = 0.3f;
inline constexpr float kViewDistance = 5.2f;
// The bear lies down at most this far from where it was
inline constexpr float kSearchRadius = 12.0f;

/**
 * Something that would be in the way, on the ground plane
 */
struct Obstacle {
  glm::vec2 position = glm::vec2(0.0f);
  float radius = 0.0f;
};

struct Spot {
  glm::vec2 position = glm::vec2(0.0f);
  glm::vec2 direction = glm::vec2(0.0f, 1.0f);  // length 1
};

/**
 * @param angle Between where the bear looks and the camera (seen from the bear)
 * @return From the bear to the camera on the ground plane (length 1)
 */
glm::vec2 ToCamera(glm::vec2 direction, float angle);

/**
 * @param saved Where the bear was and where it looked
 * @param ground Height of the ground, false: nobody can lie there (the sea)
 * @return A spot close to it with a clear view (the saved one if it has one, or
 * if there is no better one)
 */
Spot Find(Spot saved, const std::vector<Obstacle>& obstacles,
          const std::function<bool(glm::vec2, float&)>& ground);

/**
 * @return The trees, bushes, boulders and logs around a point
 */
std::vector<Obstacle> FindObstacles(const world::WorldGenerator& world,
                                    glm::vec2 position);
}  // namespace rest
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_RESTSPOT_HPP_
