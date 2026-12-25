#ifndef BIBO_SCENE_PLACES_HPP_
#define BIBO_SCENE_PLACES_HPP_
#include <glm/glm.hpp>
#include <vector>

namespace bibo {
namespace world {
class WorldGenerator;
}
namespace scene {
/**
 * Where things to find go on the island and around it. Everything comes from
 * the queries of the world (height, sea level, caves, the track, the landmarks)
 * and is the same every time; no place is a fixed coordinate, so the places
 * still fit when the island changes.
 */
namespace places {
/**
 * @return true if the bear can walk there: dry, about level, not in a cave and
 * not in an object of the track
 */
bool IsWalkable(const world::WorldGenerator& world, glm::vec2 position);
/**
 * @return true if nothing of the ground is between two points (trees do not
 * count)
 */
bool HasSight(const world::WorldGenerator& world, glm::vec3 from, glm::vec3 to);

/**
 * Where the honeycombs are: at the points of interest, beside the race track
 * (some have to be jumped for), along the foot paths and in the forest
 * @return Honeycombs::kCount places, fewer only if the island has no room
 */
std::vector<glm::vec3> FindHoneycombs(const world::WorldGenerator& world);

/**
 * An ice floe off the coast
 */
struct Floe {
  // In the middle, at the sea level
  glm::vec3 center = glm::vec3(0.0f);
  float radius = 1.0f;
  float yaw = 0.0f;
  glm::vec2 to_coast = glm::vec2(1.0f, 0.0f);  // towards the island
};
/**
 * Ice floes all around the island in water that is deep enough to swim, the
 * last one is the farthest from the coast
 */
std::vector<Floe> FindFloes(const world::WorldGenerator& world, int count);
}  // namespace places
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_PLACES_HPP_
