#include "OpeningQuest.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "../World/DayCycle.hpp"

namespace bibo::scene {

namespace {
// How fast the time of the story catches up with the bear, e.g. after a skipped
// cutscene (hours per second, mist per second)
const float kHourRate = 0.16f, kMistRate = 0.16f;
const float kSunnyMist = 0.2f;  // when the bear sees the bay from the lookout
// The raccoons say how to push when the whale did not move for this long
const float kStuckTime = 11.0f;
const float kNudge = 0.002f;  // the whale moved
}  // namespace

void OpeningQuest::SetStage(Stage stage) {
  stage_ = stage;
  stage_time_ = 0.0f;
  script_.clear();
  next_line_ = 0;
  script_started_ = false;
  remarks_ = 0;
}

void OpeningQuest::Begin() {
  dialog_ = Dialog();
  SetStage(Stage::kSleeping);
  completed_ = bear_woken_ = false;
  completed_age_ = -1.0f;
  hour_ = kSleepHour;
  mist_ = 1.0f;
  whale_progress_ = stuck_time_ = 0.0f;
  events_.clear();
}

void OpeningQuest::SetCompleted() {
  Begin();
  SetStage(Stage::kIdle);
  completed_ = true;
}

void OpeningQuest::Abort() {
  if (IsActive()) {
    Begin();
  } else {
    dialog_ = Dialog();  // the last remark after the farewell
    events_.clear();
  }
  completed_age_ = -1.0f;
}

float OpeningQuest::GetCompletedAge() const {
  return completed_age_ >= 0.0f ? completed_age_
                                : std::numeric_limits<float>::infinity();
}

std::string OpeningQuest::GetPartnerName(int partner) const {
  return partner == kPip ? kPipName : partner == kMo ? kMoName : "";
}

int OpeningQuest::GetConversationPartner() const {
  if (IsPlayerInControl() || !dialog_.IsOpen() || dialog_.IsPassing()) {
    return -1;
  }
  return dialog_.GetSpeaker() == kMoName ? kMo : kPip;
}

Quest::Marker OpeningQuest::GetMarker(int partner) const {
  const bool leading =
      stage_ == Stage::kFollowing || stage_ == Stage::kDescending;
  const bool shown = partner == kPip     ? leading
                     : partner == kWhale ? stage_ == Stage::kPushing
                                         : false;
  return shown ? Marker::kNew : Marker::kNone;
}

std::string OpeningQuest::GetObjective() const {
  switch (stage_) {
    case Stage::kFollowing:
      return "Follow Pip and Mo up the hill";
    case Stage::kDescending:
      return "Follow Pip and Mo down to the bay";
    case Stage::kPushing:
      return "Push the whale back into the sea";
    default:
      return "";
  }
}

void OpeningQuest::StartScript(std::vector<Line> script) {
  script_ = std::move(script);
  next_line_ = 0;
  script_started_ = true;
  OpenNextLine();
}

bool OpeningQuest::OpenNextLine() {
  if (next_line_ >= script_.size()) {
    return false;
  }
  const Line line = script_[next_line_++];
  if (line.wakes_bear && !bear_woken_) {
    bear_woken_ = true;
    events_.push_back(Event::kWoken);
  }
  dialog_.Open(GetPartnerName(line.partner), {line.text});
  return true;
}

void OpeningQuest::FinishScript() {
  switch (stage_) {
    case Stage::kWaking:
      if (!bear_woken_) {  // the conversation was cancelled
        bear_woken_ = true;
        events_.push_back(Event::kWoken);
      }
      events_.push_back(Event::kSetOff);
      SetStage(Stage::kFollowing);
      break;
    case Stage::kMeeting:
      events_.push_back(Event::kPushStarted);
      SetStage(Stage::kPushing);
      stuck_time_ = 0.0f;
      break;
    case Stage::kFarewell:
      events_.push_back(Event::kCompleted);
      SetStage(Stage::kIdle);
      completed_ = true;
      completed_age_ = 0.0f;
      dialog_.Say(kPipName, "See you around, friend!");
      break;
    default:
      break;
  }
}

void OpeningQuest::Remark(std::size_t index, int partner, const char* text) {
  if (remarks_ == index && !dialog_.IsOpen()) {
    dialog_.Say(GetPartnerName(partner), text);
    ++remarks_;
  }
}

void OpeningQuest::UpdateRemarks(const Situation& situation) {
  const float progress = situation.trail_progress;
  switch (stage_) {
    case Stage::kFollowing:
      if (stage_time_ > 0.5f) {
        Remark(0, kPip, "This way! Stay close, the mist is thick.");
      }
      if (progress > 0.3f) {
        Remark(1, kMo, "Something splashed out there all night long...");
      }
      if (progress > 0.7f) {
        Remark(2, kPip, "Up here! You can see the whole bay from the top.");
      }
      break;
    case Stage::kSunrise:
      if (stage_time_ > 1.2f) {
        Remark(0, kPip, "Wait... look!");
      }
      if (stage_time_ > 5.0f) {
        Remark(1, kMo, "Oh. That never gets old.");
      }
      if (stage_time_ > kLookAtBayTime + 1.5f) {
        Remark(2, kPip, "And there, down at the water! Do you see it?");
      }
      break;
    case Stage::kDescending:
      if (stage_time_ > 0.5f) {
        Remark(0, kPip, "Come on, all the way down!");
      }
      if (progress > 0.5f) {
        Remark(1, kMo, "Everybody is there already. Even the badgers!");
      }
      break;
    case Stage::kPushing:
      if (stage_time_ > 1.0f) {
        Remark(0, kPip, "Every wave lifts it a little. Push!");
      }
      if (whale_progress_ > 0.35f) {
        Remark(1, kMo, "It moved! IT MOVED!");
      }
      if (whale_progress_ > 0.75f) {
        Remark(2, kPip, "Almost there! One more big push!");
      }
      if (stuck_time_ > kStuckTime && !dialog_.IsOpen()) {
        dialog_.Say(kPipName, "Stand at its nose and push towards the sea!");
        stuck_time_ = 0.0f;
      }
      break;
    case Stage::kRescued:
      if (stage_time_ > 1.0f) {
        Remark(0, kMo, "It's swimming! It's swimming!");
      }
      if (stage_time_ > 8.0f) {
        Remark(1, kPip, "Goodbye, big friend!");
      }
      break;
    default:
      break;
  }
}

void OpeningQuest::UpdateTime(float time_delta, const Situation& situation) {
  float hour = hour_, mist = mist_;
  const float progress = std::clamp(situation.trail_progress, 0.0f, 1.0f);
  const float bay_mist = world::DayCycle::MistAt(kEndHour);
  switch (stage_) {
    case Stage::kIdle:
      return;
    case Stage::kSleeping:
    case Stage::kWaking:
      hour = kSleepHour;
      mist = 1.0f;
      break;
    case Stage::kFollowing:
      hour = std::lerp(kSleepHour, kLookoutHour, progress);
      break;
    case Stage::kSunrise: {
      const float t = std::min(stage_time_ / kSunriseTime, 1.0f);
      hour = std::lerp(kLookoutHour, kSunUpHour, t);
      // The mist lifts when the sun is there and the bear looks at the bay
      mist =
          std::lerp(1.0f, kSunnyMist, std::clamp(1.6f * t - 0.2f, 0.0f, 1.0f));
      break;
    }
    case Stage::kDescending:
      hour = std::lerp(kSunUpHour, kBayHour, progress);
      mist = kSunnyMist;
      break;
    case Stage::kMeeting:
      hour = kBayHour;
      mist = kSunnyMist;
      break;
    case Stage::kPushing:
      hour = std::lerp(kBayHour, kEndHour, whale_progress_);
      mist = std::lerp(kSunnyMist, bay_mist, whale_progress_);
      break;
    case Stage::kRescued:
    case Stage::kFarewell:
      hour = kEndHour;
      mist = bay_mist;
      break;
  }
  // The time never goes back, and neither the sun nor the mist jump
  hour_ = std::clamp(hour, hour_, hour_ + kHourRate * time_delta);
  mist_ = std::clamp(mist, mist_ - kMistRate * time_delta,
                     mist_ + kMistRate * time_delta);
}

void OpeningQuest::Update(float time_delta, const Situation& situation) {
  if (time_delta <= 0.0f) {
    return;
  }
  if (completed_age_ >= 0.0f) {
    completed_age_ += time_delta;
  }
  dialog_.Update(time_delta, situation.dialog);
  for (int sound = dialog_.TakeSounds(); sound > 0; --sound) {
    events_.push_back(dialog_.GetSpeaker() == kMoName ? Event::kMoSound
                                                      : Event::kPipSound);
  }
  int choice;
  const bool line_ended = dialog_.TakeEnded(choice);
  if (stage_ == Stage::kIdle) {
    return;
  }
  stage_time_ += time_delta;
  if (situation.whale_progress > whale_progress_ + kNudge) {
    stuck_time_ = 0.0f;
    whale_progress_ = situation.whale_progress;
  } else {
    stuck_time_ += time_delta;
  }

  if (line_ended && script_started_) {
    // Cancel leaves out the rest of the conversation
    if (situation.dialog.cancel || !OpenNextLine()) {
      FinishScript();
    }
  }
  const bool guides_ready = situation.guides_here || stage_time_ > kMaxWait;
  const bool skipped =
      CanSkip() && (situation.dialog.confirm || situation.dialog.cancel);
  switch (stage_) {
    case Stage::kSleeping:
      if (situation.playing) {
        SetStage(Stage::kWaking);
      }
      break;
    case Stage::kWaking:
      if (!script_started_ && guides_ready) {
        StartScript(
            {{kPip, "Psst! Hey, little bear! Are you awake?"},
             {kMo, "It isn't awake."},
             {kPip, "WAKE UP!", true},
             {kMo, "Good morning! Well... it isn't quite morning yet. Sorry."},
             {kPip,
              "Something is going on down in the bay. Something BIG was washed "
              "ashore in the night!"},
             {kMo,
              "Everybody is on the way there. But nobody is as strong as "
              "you are."},
             {kPip, "Come with us! We know the way, even in the mist."}});
      }
      break;
    case Stage::kFollowing:
    case Stage::kDescending:
      if (situation.at_bay) {
        // (also without the lookout, if the player knows a short cut)
        dialog_.Close();
        dialog_.TakeEnded(choice);
        events_.push_back(Event::kBayReached);
        SetStage(Stage::kMeeting);
      } else if (stage_ == Stage::kFollowing && situation.at_lookout) {
        dialog_.Close();
        dialog_.TakeEnded(choice);
        events_.push_back(Event::kSunrise);
        SetStage(Stage::kSunrise);
      }
      break;
    case Stage::kSunrise:
      if (skipped || stage_time_ > kSunriseTime) {
        dialog_.Close();
        dialog_.TakeEnded(choice);
        events_.push_back(Event::kSunriseOver);
        SetStage(Stage::kDescending);
      }
      break;
    case Stage::kMeeting:
      if (!script_started_ && (guides_ready || stage_time_ > 2.5f)) {
        StartScript(
            {{kPip, "There it is. A whale! The storm threw it onto the beach."},
             {kMo, "We pushed and pushed, all of us. It didn't move at all."},
             {kPip,
              "But you are a BEAR! A small one, but still. Go to its nose and "
              "push it back into the sea!"}});
      }
      break;
    case Stage::kPushing:
      if (situation.whale_progress >= 1.0f) {
        dialog_.Close();
        dialog_.TakeEnded(choice);
        events_.push_back(Event::kWhaleAfloat);
        SetStage(Stage::kRescued);
      }
      break;
    case Stage::kRescued:
      if (skipped || situation.whale_gone || stage_time_ > kRescueTime) {
        dialog_.Close();
        dialog_.TakeEnded(choice);
        SetStage(Stage::kFarewell);
      }
      break;
    case Stage::kFarewell:
      if (!script_started_ && guides_ready) {
        StartScript(
            {{kPip, "We did it! Nobody pushes like a bear. Thank you!"},
             {kMo, "And now the whole day is still ahead of us!"},
             {kPip,
              "Bober has a race track in the middle of the island and is "
              "always looking for someone fast."},
             {kMo,
              "Mishka lies at the big pool there and dreams of salmon. And "
              "Chonk hears ghosts up at the standing stones."},
             {kPip, "Or just follow your nose. The island is all yours!"}});
      }
      break;
    case Stage::kIdle:
      break;
  }
  UpdateRemarks(situation);
  UpdateTime(time_delta, situation);
}

std::vector<OpeningQuest::Event> OpeningQuest::TakeEvents() {
  return std::exchange(events_, {});
}

Quest::Reaction OpeningQuest::React(Event event) {
  Reaction reaction;
  reaction.speak = event == Event::kPipSound || event == Event::kMoSound;
  reaction.partner = event == Event::kMoSound ? kMo : kPip;
  // Pip jumps to wake up the bear
  reaction.cheer = event == Event::kWoken || event == Event::kWhaleAfloat ||
                   event == Event::kCompleted;
  return reaction;
}

}  // namespace bibo::scene
