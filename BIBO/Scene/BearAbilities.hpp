#ifndef BIBO_SCENE_BEARABILITIES_HPP_
#define BIBO_SCENE_BEARABILITIES_HPP_

namespace bibo {
namespace scene {
/**
 * What the bear found makes it move better (BearCharacter): the honey
 * (Honeycombs), the chest of the captain and a fallen star (Adventure)
 */
struct BearAbilities {
  // Times the speed or the height of a bear without honey
  float swimming = 1.0f, jumping = 1.0f, running = 1.0f;

  bool operator==(const BearAbilities&) const = default;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_BEARABILITIES_HPP_
