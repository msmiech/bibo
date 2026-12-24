#ifndef BIBO_SCENE_TRUNKFINDER_HPP_
#define BIBO_SCENE_TRUNKFINDER_HPP_
#include <functional>
#include <glm/glm.hpp>

#include "../Physics/Physics.hpp"
#include "TrunkClimb.hpp"

namespace bibo {
namespace scene {
/**
 * Looks for a tree that an animal can climb among the static bodies around it:
 * something round, thin and upright that goes on further up (not a rock, a wall
 * or a slope)
 * @param ground Height of the ground
 * @param from Where the animal is, on the ground
 * @param threat What it runs away from: a tree in that direction is no use
 * @param trunk The closest one
 * @return false if there is none
 */
bool FindTrunk(const physics::PhysicsWorld& physics,
               const std::function<float(glm::vec2 position)>& ground,
               glm::vec3 from, glm::vec3 threat, Trunk& trunk);
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_TRUNKFINDER_HPP_
