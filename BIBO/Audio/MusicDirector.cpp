#include "MusicDirector.hpp"

namespace bibo::audio {

Track MusicDirector::TrackOfPlace(const MusicSituation& situation) {
  near_stones_ =
      situation.stones_distance < (near_stones_ ? kStonesFar : kStonesNear);
  if (near_stones_) {
    return Track::kStones;
  }
  return situation.in_water ? Track::kWater : Track::kIsland;
}

void MusicDirector::Update(float time_delta, const MusicSituation& situation) {
  level_ = situation.paused    ? kPausedLevel
           : situation.talking ? kTalkingLevel
                               : 1.0f;
  if (situation.paused && !situation.main_menu) {
    return;  // the game stands still, the music goes on quietly
  }
  track_time_ += time_delta;
  const Track place = TrackOfPlace(situation);

  Track wanted = place;
  bool at_place = false;
  if (situation.main_menu || situation.dawn) {
    wanted = Track::kMenu;
  } else if (situation.racing) {
    wanted = Track::kRace;
  } else if (situation.fishing) {
    wanted = Track::kWater;
  } else {
    at_place = true;
  }

  if (wanted == track_) {
    waiting_time_ = 0.0f;
    at_place_ = at_place;
    return;
  }
  if (at_place && at_place_) {
    // From one place to another
    waiting_time_ += time_delta;
    const float wait = wanted == Track::kIsland ? kLeaveTime : kEnterTime;
    if (waiting_time_ < wait || track_time_ < kMinTime) {
      return;
    }
  }
  track_ = wanted;
  at_place_ = at_place;
  track_time_ = 0.0f;
  waiting_time_ = 0.0f;
}

}  // namespace bibo::audio
