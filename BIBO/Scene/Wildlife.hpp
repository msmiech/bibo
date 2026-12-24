#ifndef BIBO_SCENE_WILDLIFE_HPP_
#define BIBO_SCENE_WILDLIFE_HPP_
#include <cstddef>
#include <cstdint>
#include <functional>
#include <glm/glm.hpp>
#include <unordered_map>
#include <vector>

#include "Badger.hpp"
#include "Seagull.hpp"
#include "Squirrel.hpp"

namespace bibo {
namespace scene {
/**
 * The wild animals that roam the island: squirrels in the forest, badgers at
 * its edges and seagulls on the shores. The island has many places where one
 * lives (dens: the same ones every time, from the position), but only a few
 * animals of every kind exist. They live at the dens around the bear; when the
 * bear goes on, the ones it left behind move to the dens ahead of it. They only
 * come and go where the camera does not see it. So the whole island is
 * inhabited for the price of a handful of animals.
 *
 * They warn each other: when one runs away from the bear, the others of its
 * kind close to it stop and look, the gulls take off together.
 *
 * The animals close to the bear and the ones the camera sees are updated in
 * every frame, the others only every few frames (with the time that passed).
 */
class Wildlife {
 public:
  enum class Kind { kSquirrel, kBadger, kSeagull, kCount };
  static constexpr int kKindCount = static_cast<int>(Kind::kCount);

  // How many animals of every kind exist
  static constexpr std::size_t kSquirrelCount = 6, kBadgerCount = 3,
                               kSeagullCount = 8;
  // The island is divided into cells of this size, each with a few places
  // where an animal could live
  static constexpr float kCellSize = 24.0f;
  // Animals settle at the dens within this distance of the bear, and leave
  // when they are further from it than the second one
  static constexpr float kSettleRadius = 72.0f, kLeaveRadius = 100.0f;
  // Every this many seconds the animals are counted: who leaves, who settles
  static constexpr float kCensusInterval = 0.5f;
  // Animals further from the bear than this that the camera does not see are
  // only updated every kFarInterval frames
  static constexpr float kNearDistance = 40.0f;
  static constexpr int kFarInterval = 4;
  // Animals notice within this distance when another one of their kind gets
  // frightened (gulls stand further apart than they hear each other)
  static constexpr float kAlarmDistance = 16.0f, kFlockDistance = 10.0f;

  /**
   * A place where an animal of a kind lives
   */
  struct Den {
    Kind kind = Kind::kSquirrel;
    glm::vec2 position = glm::vec2(0.0f);
    std::uint32_t id = 0;  // the same for the same place, also the seed
  };

  /**
   * What the animals need to know about the island
   */
  struct Island {
    // Could an animal of a kind live at a point (squirrels in the forest, gulls
    // on the shore)?
    std::function<bool(Kind kind, glm::vec2 position)> habitat;
    // Where squirrels and badgers can walk, what is in their way
    Roamer::Ground ground;
    Roamer::Path path;
    // The trees that the squirrels climb (nullptr: none)
    Roamer::Trees trees;
    // Where a gull can stand, and what is under it in the air
    Seagull::Ground shore;
    Seagull::Surface surface;
  };
  /**
   * Who looks at the island: the camera
   */
  struct Viewer {
    glm::vec3 position = glm::vec3(0.0f);
    // Is a point in its view? nullptr: it sees nothing
    std::function<bool(glm::vec3 point)> sees;
  };
  // The viewer does not notice an animal appear or disappear further away than
  // this
  static constexpr float kNoticeDistance = 60.0f;
  // No animal appears closer to the bear than this (it would run away at once)
  static constexpr float kMinSettleDistance = 20.0f;

  explicit Wildlife(Island island);

  /**
   * @param bear Where the bear is, bear_head: where its head is (the animals
   * look at it)
   * @param viewer The animals it sees are updated in every frame, and none
   * comes or goes where it would notice
   */
  void Update(float time_delta, glm::vec3 bear, glm::vec3 bear_head,
              const Viewer& viewer);
  /**
   * Nobody looks
   */
  void Update(float time_delta, glm::vec3 bear, glm::vec3 bear_head);
  /**
   * All animals away; they settle around the bear in the next update (also
   * where the camera sees them, as at the start of the game)
   */
  void Reset();

  std::vector<Squirrel>& GetSquirrels() { return squirrels_; }
  const std::vector<Squirrel>& GetSquirrels() const { return squirrels_; }
  std::vector<Badger>& GetBadgers() { return badgers_; }
  const std::vector<Badger>& GetBadgers() const { return badgers_; }
  std::vector<Seagull>& GetSeagulls() { return seagulls_; }
  const std::vector<Seagull>& GetSeagulls() const { return seagulls_; }
  /**
   * @return How many animals are in the world right now
   */
  int GetPresentCount() const;
  /**
   * @return How many animals were updated by the last Update
   */
  int GetUpdatedCount() const { return updated_count_; }
  /**
   * The places of a cell where animals live (the same every time)
   * @param x, z Index of the cell: it covers kCellSize from (x, z) * kCellSize
   */
  std::vector<Den> DensOfCell(int x, int z) const;
  /**
   * @return The dens within a distance of a point, the closest first
   */
  std::vector<Den> FindDens(glm::vec2 center, float radius);

 private:
  /**
   * An animal of any kind, for what is the same for all of them
   */
  struct Resident {
    Kind kind;
    std::size_t index;      // in the list of its kind
    std::uint32_t den = 0;  // id of its den while it is in the world
    float pending = 0.0f;   // time it has not been updated for
  };

  bool IsPresent(const Resident& resident) const;
  glm::vec3 PositionOf(const Resident& resident) const;
  bool Settle(Resident& resident, const Den& den);
  void Leave(Resident& resident);
  void Advance(Resident& resident, float time_delta, glm::vec3 bear_head);
  /**
   * Who got frightened in this update warns the others
   */
  void SpreadAlarms(glm::vec3 bear);
  /**
   * The animals far behind the bear leave, the free ones settle at the dens
   * around it
   */
  void Census(glm::vec3 bear, const Viewer& viewer);

  Island island_;
  std::vector<Squirrel> squirrels_;
  std::vector<Badger> badgers_;
  std::vector<Seagull> seagulls_;
  std::vector<Resident> residents_;
  // The dens of the cells that were looked at so far
  std::unordered_map<std::uint64_t, std::vector<Den>> cells_;
  float census_time_ = 0.0f;
  bool settled_ = false;  // false: the next census does not care who sees it
  int frame_ = 0;
  int updated_count_ = 0;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_WILDLIFE_HPP_
