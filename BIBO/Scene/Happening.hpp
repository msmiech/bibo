#ifndef BIBO_SCENE_HAPPENING_HPP_
#define BIBO_SCENE_HAPPENING_HPP_

namespace bibo {
namespace scene {
/**
 * Something the bear did or found outside of the quests (for the sounds), see
 * Adventure
 */
struct Happening {
  enum class Type {
    // What the bear does (BearFeedback)
    kStep,
    kJump,
    kLanding,
    kStroke,       // a paddle stroke in the water
    kKnockedOver,  // by a hedgehog
    // What it finds (Honeycombs, OpenSea)
    kHoneycomb,  // index: how many in a row
    kPerk,       // the honey made the bear stronger
    kLetter,
    kChestLocked,
    kChestOpened,
    // What it comes across (Encounters, OpenSea)
    kStarFalls,
    kStarLands,
    kStarFound,
    kFireflies,  // index: 0 they come, 1 the bear followed them
    kWhale,      // it blows
    kDolphins,
    kAchievement
  };

  Type type = Type::kStep;
  float strength = 1.0f;  // 0 to 1, e.g. how hard the bear landed
  int index = 0;

  bool operator==(const Happening&) const = default;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_HAPPENING_HPP_
