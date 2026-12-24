#ifndef BIBO_SCENE_AMBIENCE_HPP_
#define BIBO_SCENE_AMBIENCE_HPP_
#include <cstdint>
#include <functional>
#include <glm/glm.hpp>
#include <random>
#include <vector>

#include "Effects.hpp"

namespace bibo {
namespace scene {
/**
 * Small life around the bear that has no meaning for the game: butterflies that
 * flutter over the ground and leaves that fall in the forest. They are always
 * where the bear is, so that a few are enough for the whole island.
 */
class Ambience {
 public:
  static constexpr int kButterflyCount = 6;
  // They live within this distance of the bear and fly away from it when it
  // comes closer than kShyness
  static constexpr float kRange = 26.0f, kShyness = 3.5f;

  struct Butterfly {
    glm::vec3 position = glm::vec3(0.0f);
    float yaw = 0.0f;
    float flap = 0.0f;   // how far the wings are up (radians)
    float scale = 0.0f;  // 0: hidden
    bool blue = false;
  };
  struct Island {
    // Is there dry land? height: of the ground
    std::function<bool(glm::vec2 position, float& height)> land;
    // How dense the forest is, 0 to 1
    std::function<float(glm::vec2 position)> forest;
  };

  Ambience(Island island, std::uint32_t seed);

  void Update(float time_delta, glm::vec3 bear, Effects& effects);
  const std::vector<Butterfly>& GetButterflies() const { return butterflies_; }

 private:
  void Place(Butterfly& butterfly, glm::vec3 bear);

  Island island_;
  std::mt19937 random_;
  std::vector<Butterfly> butterflies_;
  float time_ = 0.0f;
  float leaf_time_ = 0.0f;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_AMBIENCE_HPP_
