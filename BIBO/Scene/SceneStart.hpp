#ifndef BIBO_SCENE_SCENESTART_HPP_
#define BIBO_SCENE_SCENESTART_HPP_
#include <glm/glm.hpp>

#include "../Util/SaveFile.hpp"
#include "../World/DayCycle.hpp"

namespace bibo {
namespace scene {
/**
 * Where the bear is when the game starts
 */
struct SceneStart {
  enum class Kind {
    // Behind the starting line of the race track, without the opening quest
    // (the demos and the tests)
    kRaceTrack,
    kOpening,  // asleep in the den, the opening quest begins
    kPlace     // it rests where it was when the game was saved
  };
  Kind kind = Kind::kRaceTrack;
  // For kPlace: on the ground plane, where it looks (length 1), the time of the
  // day
  glm::vec2 position = glm::vec2(0.0f);
  glm::vec2 direction = glm::vec2(0.0f, -1.0f);
  float hour = world::DayCycle::kMorning;

  /**
   * @return The start of a saved game: the place where the bear was, the
   * opening quest if it was not completed yet (or nothing was saved)
   */
  static SceneStart Load(const SaveFile& file);
  /**
   * Saves the place (nothing if it is not one)
   */
  void Save(SaveFile& file) const;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_SCENESTART_HPP_
