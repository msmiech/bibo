#ifndef BIBO_SCENE_EVENTS_HPP_
#define BIBO_SCENE_EVENTS_HPP_
#include <variant>
#include <vector>

#include "Happening.hpp"
#include "OpeningQuest.hpp"
#include "RaceQuest.hpp"
#include "SalmonQuest.hpp"
#include "StonesQuest.hpp"

namespace bibo {
namespace scene {
/**
 * Something the animals did (for the sounds)
 */
enum class AnimalEvent {
  kRaccoonChatter,  // raccoons that talk or cheer
  kSplash           // the bear fell into the water
};

/**
 * Something that happened in the scene: on a quest, by an animal or on the
 * adventures of the bear outside of the quests
 */
using SceneEvent =
    std::variant<OpeningQuest::Event, RaceQuest::Event, SalmonQuest::Event,
                 StonesQuest::Event, AnimalEvent, Happening>;

/**
 * What happened in the scene since it was taken last (e.g. for the sounds and
 * the messages of the game), in the order it happened
 */
class EventQueue {
 public:
  void Push(SceneEvent event) { events_.push_back(event); }
  /**
   * @return The events since the last call
   */
  std::vector<SceneEvent> Take() {
    std::vector<SceneEvent> result;
    result.swap(events_);
    return result;
  }
  void Clear() { events_.clear(); }
  /**
   * @return The events that were not taken yet
   */
  const std::vector<SceneEvent>& GetAll() const { return events_; }

 private:
  std::vector<SceneEvent> events_;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_EVENTS_HPP_
