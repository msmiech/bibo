#ifndef BIBO_SCENE_ACHIEVEMENTS_HPP_
#define BIBO_SCENE_ACHIEVEMENTS_HPP_
#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace bibo {
namespace scene {
/**
 * What the game counts for the achievements
 */
enum class Statistic {
  kHoneycombs,  // collected
  kLetters,     // of the captain, found in bottles
  kTreasures,   // chests opened
  kRacesWon,
  kFastRaces,  // laps faster than Achievements::kFastLap
  kFishingTrips,
  kSalmon,  // eaten up
  kStonesReports,
  kPlaces,  // different points of interest visited
  kSwum,    // metres
  kJumps,
  kHedgehogs,  // bumped into one
  kStars,      // fallen stars found in time
  kFireflies,  // followed to the honey
  kWhales,     // seen
  kDolphins,   // swam with them
  kRescues,    // whales pushed back into the sea
  kCount
};
constexpr std::size_t kStatisticCount =
    static_cast<std::size_t>(Statistic::kCount);

/**
 * The achievements of the game: a table of definitions and the counters that
 * unlock them. An unlocked achievement stays unlocked. Knows nothing about the
 * scene, a window or a service like Steam: a list for a menu can be made from
 * GetDefinitions and GetProgress, a service can take the ids.
 */
class Achievements {
 public:
  struct Definition {
    const char* id;  // in the save file, never changes
    const char* title;
    const char* text;
    Statistic statistic;
    float goal;  // unlocked when the statistic gets there
  };

  // The lap of a fast race (seconds)
  static constexpr float kFastLap = 90.0f;

  static const std::vector<Definition>& GetDefinitions();
  /**
   * The name of a statistic in the save file
   */
  static const char* GetName(Statistic statistic);

  Achievements() : unlocked_(GetDefinitions().size(), false) {}

  void Add(Statistic statistic, float amount = 1.0f) {
    Raise(statistic, Get(statistic) + amount);
  }
  /**
   * The statistic is at least this much (it never goes down)
   */
  void Raise(Statistic statistic, float value);
  float Get(Statistic statistic) const {
    return values_[static_cast<std::size_t>(statistic)];
  }

  bool IsUnlocked(std::size_t achievement) const {
    return unlocked_[achievement];
  }
  int GetUnlockedCount() const;
  /**
   * @return 0 to 1: how far the bear is
   */
  float GetProgress(std::size_t achievement) const;
  /**
   * @return The achievements that were unlocked since the last call
   */
  std::vector<std::size_t> TakeUnlocked();
  /**
   * From the save file: unlocked without telling the player again
   * @return false if there is no achievement with the id
   */
  bool Restore(const std::string& id);

 private:
  std::array<float, kStatisticCount> values_{};
  std::vector<bool> unlocked_;
  std::vector<std::size_t> news_;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_ACHIEVEMENTS_HPP_
