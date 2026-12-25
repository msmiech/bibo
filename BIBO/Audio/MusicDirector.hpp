#ifndef BIBO_AUDIO_MUSICDIRECTOR_HPP_
#define BIBO_AUDIO_MUSICDIRECTOR_HPP_
#include <limits>

#include "Music.hpp"

namespace bibo {
namespace audio {
/**
 * What the game does in a frame, as far as the music cares
 */
struct MusicSituation {
  bool main_menu = false;
  bool paused = false;
  bool talking = false;   // in a conversation
  bool dawn = false;      // the game began, the sun did not rise yet
  bool racing = false;    // from the way to the starting line on
  bool fishing = false;   // on the quest of the salmon
  bool in_water = false;  // swimming or wading deep
  // To the middle of the standing stones (horizontally)
  float stones_distance = std::numeric_limits<float>::max();
};

/**
 * Chooses the track that suits the game. The menu and the quests begin and end
 * when the player wants it: their music follows at once. The places on the
 * island (the water, the stones) have to last for a moment, and no two changes
 * between them follow each other quickly: the music does not flip while the
 * bear plays at the edge of the water.
 */
class MusicDirector {
 public:
  // The stones are close within this distance, and far again beyond the second
  // (meters)
  static constexpr float kStonesNear = 24.0f, kStonesFar = 34.0f;
  // How long the bear is in the water, or out of it (or at the stones or away
  // from them), before the music changes (seconds)
  static constexpr float kEnterTime = 1.5f, kLeaveTime = 4.0f;
  // At least this long from one change between places to the next (seconds)
  static constexpr float kMinTime = 8.0f;
  // Volume while the game is paused or somebody talks
  static constexpr float kPausedLevel = 0.45f, kTalkingLevel = 0.7f;

  void Update(float time_delta, const MusicSituation& situation);

  Track GetTrack() const { return track_; }
  /**
   * @return The volume of the music, 0 to 1
   */
  float GetLevel() const { return level_; }

 private:
  /**
   * @return The track of the place where the bear is right now
   */
  Track TrackOfPlace(const MusicSituation& situation);

  Track track_ = Track::kMenu;
  float level_ = 1.0f;
  bool at_place_ = false;  // the music follows the place, not a quest
  bool near_stones_ = false;
  float track_time_ = 0.0f;    // since the last change
  float waiting_time_ = 0.0f;  // since the place asks for another track
};
}  // namespace audio
}  // namespace bibo

#endif  // BIBO_AUDIO_MUSICDIRECTOR_HPP_
