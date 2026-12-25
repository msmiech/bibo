#ifndef BIBO_WORLD_TRACKLAYOUT_HPP_
#define BIBO_WORLD_TRACKLAYOUT_HPP_
#include <glm/glm.hpp>
#include <vector>

namespace bibo {
namespace world {
class WorldGenerator;

/**
 * What stands along the race track, so that it reads as a place that somebody
 * laid out: a gate of two standing stones at every checkpoint, a signpost at
 * every sharp bend, a character for every stretch between two gates (pines, a
 * meadow, dead wood, mushrooms, boulders, ...), trees that fell across the
 * canyon and the places where the hedgehogs live. Everything is found from the
 * track, the pools, the caves and the foot paths (no coordinates), stands
 * beside the trail and on dry ground. Deterministic like the rest of the world.
 */
class TrackLayout {
 public:
  /**
   * What grows and lies on the slopes beside a stretch of the track
   */
  enum class Character {
    kForest,     // spruces, as everywhere
    kPines,      // tall pines
    kMeadow,     // open grass with a few young trees
    kDeadwood,   // thin forest, many logs and stumps, a fallen tree
    kMushrooms,  // red mushrooms everywhere
    kBoulders    // boulders at the edges of the floor, a fallen tree
  };

  /**
   * Two standing stones left and right of the trail at a checkpoint
   */
  struct Gate {
    float distance = 0.0f;  // along the track
    glm::vec2 left = glm::vec2(0.0f), right = glm::vec2(0.0f);
  };
  /**
   * A standing stone with an arrow at the outside of a bend, where runners look
   * when they come up to it
   */
  struct Sign {
    float distance = 0.0f;                 // of the bend along the track
    glm::vec2 position = glm::vec2(0.0f);  // of the stone
    glm::vec2 facing = glm::vec2(0.0f);    // towards the runners
    bool left = false;                     // the track turns left
  };
  /**
   * A trunk from one side of the canyon to the other, high above the trail
   */
  struct FallenTree {
    float distance = 0.0f;  // along the track
    // the ends of its axis, both in the walls of the canyon
    glm::vec3 from = glm::vec3(0.0f), to = glm::vec3(0.0f);
    float radius = 0.0f;
  };
  struct Boulder {
    glm::vec2 position = glm::vec2(0.0f);
    float scale = 1.0f;
  };

  // Everything keeps this distance from the edge of the trail
  static constexpr float kTrailClearance = 1.0f;
  // The gates may stand this far from the checkpoint along the track (it is
  // passed within a larger radius)
  static constexpr float kMaxGateShift = 9.0f;
  // Bends that turn at least this much (degrees) over 24 units get a sign
  static constexpr float kSignTurn = 34.0f;
  // The room under a fallen tree (the bear jumps, the camera is above it)
  static constexpr float kFallenTreeRoom = 6.0f;
  static constexpr float kSignStoneScale = 1.5f, kGateStoneScale = 1.25f;
  // Radius of the trunk (Model::kLog) at scale 1
  static constexpr float kLogRadius = 0.36f;
  // The hedgehogs live at least this far (along the track) from the start and
  // the finish, and from the trailheads of the foot paths (where quests begin)
  static constexpr float kHomeStartDistance = 25.0f;
  static constexpr float kHomeTrailheadDistance = 14.0f;
  // ... and this far from the edge of a pool, so that the bear can take off and
  // land
  static constexpr float kHomePoolDistance = 7.0f;

  /**
   * @param world Its track, caves and landmarks (the layout is not used yet)
   * @param checkpoints In driving direction
   */
  TrackLayout(const WorldGenerator& world,
              const std::vector<glm::vec2>& checkpoints);

  const std::vector<Gate>& GetGates() const { return gates_; }
  const std::vector<Sign>& GetSigns() const { return signs_; }
  const std::vector<FallenTree>& GetFallenTrees() const {
    return fallen_trees_;
  }
  const std::vector<Boulder>& GetBoulders() const { return boulders_; }
  /**
   * Where the hedgehogs live: beside the trail, spread over the whole lap and
   * on both sides in turns
   */
  std::vector<glm::vec2> ChooseHomes(int count) const;

  /**
   * @param distance Along the track
   */
  Character CharacterAt(float distance) const;
  /**
   * The character of the ground beside the track, kForest further away
   */
  Character CharacterAt(glm::vec2 position) const;
  /**
   * @return false if something of the layout stands within the radius (no
   * plants there)
   */
  bool KeepsClear(glm::vec2 position, float radius) const;

 private:
  void PlaceGates(const std::vector<glm::vec2>& checkpoints);
  void PlaceSigns();
  void PlaceFallenTrees();
  void PlaceBoulders();
  /**
   * Can something stand beside the trail at a point of the floor: on dry and
   * level ground, not on the trail or a foot path and not in an object of the
   * track
   * @param radius Of what stands there
   */
  bool IsFree(glm::vec2 position, float radius) const;

  const WorldGenerator& world_;
  std::vector<Gate> gates_;
  std::vector<Sign> signs_;
  std::vector<FallenTree> fallen_trees_;
  std::vector<Boulder> boulders_;
};
}  // namespace world
}  // namespace bibo

#endif  // BIBO_WORLD_TRACKLAYOUT_HPP_
