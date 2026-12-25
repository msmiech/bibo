#ifndef BIBO_SCENE_OPENINGQUEST_HPP_
#define BIBO_SCENE_OPENINGQUEST_HPP_
#include <cstddef>
#include <string>
#include <vector>

#include "Dialog.hpp"
#include "Quest.hpp"

namespace bibo {
namespace scene {
/**
 * How the game begins: the bear sleeps in its den just before dawn (behind the
 * main menu already), when the raccoons Pip and Mo wake it up: something is
 * going on in the bay. They lead it through the mist up to the lookout above
 * the bay, where it sees the sun rise, and down to the beach. A whale was
 * washed ashore and many animals stand around it: the bear pushes it back into
 * the sea. After that the player goes wherever they want.
 *
 * It is not offered like the other quests: it begins with Begin, and until it
 * is completed Abort (the game is restarted) puts the bear back to sleep.
 *
 * Only the rules, the conversations and the time of the story; the scene tells
 * it what the bear does, the OpeningCast plays the animals.
 */
class OpeningQuest : public Quest {
 public:
  enum class Stage {
    kIdle,        // not begun, or completed
    kSleeping,    // the bear sleeps, behind the main menu
    kWaking,      // Pip and Mo come and wake it up (a conversation)
    kFollowing,   // up to the lookout
    kSunrise,     // cutscene
    kDescending,  // down to the bay
    kMeeting,     // a conversation in front of the whale
    kPushing,
    kRescued,  // cutscene: the whale swims away
    kFarewell  // a conversation: what else there is to do on the island
  };
  /**
   * Something happened (for the sounds and the messages), see TakeEvents
   */
  enum class Event {
    kPipSound,
    kMoSound,
    kWoken,        // the bear opens its eyes
    kSetOff,       // the player moves the bear for the first time
    kSunrise,      // it is at the lookout
    kSunriseOver,  // it goes on to the bay
    kBayReached,   // it sees the whale
    kPushStarted,  // the player may push
    kWhaleAfloat,
    kCompleted
  };

  // The partners of the quest (see GetPartnerCount)
  static constexpr int kPip = 0, kMo = 1, kWhale = 2;
  static constexpr const char* kPipName = "Pip";
  static constexpr const char* kMoName = "Mo";
  // The sunrise takes this long (seconds); the camera turns to the bay at the
  // second time
  static constexpr float kSunriseTime = 15.0f, kLookAtBayTime = 8.0f;
  // The player can skip a cutscene after this time (not with a button that was
  // pressed for something else just before)
  static constexpr float kSkipDelay = 1.5f;
  // The farewell of the whale takes at most this long
  static constexpr float kRescueTime = 20.0f;
  // The conversations begin without the raccoons if they are not there by then
  static constexpr float kMaxWait = 8.0f;
  // The time of the day in the story: the bear sleeps, it is at the lookout,
  // the sun is up, it is at the bay, the whale is free
  static constexpr float kSleepHour = 5.0f, kLookoutHour = 5.75f,
                         kSunUpHour = 6.7f, kBayHour = 7.2f, kEndHour = 7.6f;

  /**
   * What the bear and the others do in this frame
   */
  struct Situation : QuestSituation {
    bool playing = true;  // false: behind the main menu, the bear sleeps on
    // Pip and Mo stand next to the bear
    bool guides_here = false;
    // How far the bear is along the trail that it is on (0 to 1)
    float trail_progress = 0.0f;
    bool at_lookout = false;
    bool at_bay = false;  // in front of the whale
    // How far the whale is on its way back into the sea (0 to 1)
    float whale_progress = 0.0f;
    bool whale_gone = false;  // it dived
  };

  /**
   * A new game: the bear sleeps
   */
  void Begin();
  /**
   * The player completed it in an earlier session
   */
  void SetCompleted();
  void Update(float time_delta, const Situation& situation);
  /**
   * The game is restarted: it begins again (not when it was completed)
   */
  void Abort() override;

  Stage GetStage() const { return stage_; }
  float GetStageTime() const { return stage_time_; }
  bool HasCompleted() const { return completed_; }
  /**
   * @return Seconds since it was completed in this session, infinity if not
   */
  float GetCompletedAge() const;
  /**
   * @return true until the bear opens its eyes
   */
  bool IsBearAsleep() const {
    return stage_ == Stage::kSleeping ||
           (stage_ == Stage::kWaking && !bear_woken_);
  }
  /**
   * @return true while the player can skip the cutscene with the button that
   * goes on in a conversation
   */
  bool CanSkip() const {
    return (stage_ == Stage::kSunrise || stage_ == Stage::kRescued) &&
           stage_time_ > kSkipDelay;
  }

  // The time of the day and how much mist there is while the quest is active
  float GetHour() const { return hour_; }
  float GetMist() const { return mist_; }

  bool IsActive() const override { return stage_ != Stage::kIdle; }
  bool IsPlayerInControl() const override {
    return stage_ == Stage::kIdle || stage_ == Stage::kFollowing ||
           stage_ == Stage::kDescending || stage_ == Stage::kPushing;
  }
  const char* GetSpeaker() const override { return kPipName; }
  std::string GetPartnerName(int partner) const override;
  int GetPartnerCount() const override { return 3; }
  // The raccoons begin the conversations
  bool CanTalkTo(int /*partner*/) const override { return false; }
  int GetConversationPartner() const override;
  Marker GetMarker(int partner) const override;
  const Dialog& GetDialog() const override { return dialog_; }
  /**
   * @return What the player should do now (empty in a conversation or a
   * cutscene)
   */
  std::string GetObjective() const;
  /**
   * @return How far the whale is on its way back into the sea (0 to 1)
   */
  float GetWhaleProgress() const { return whale_progress_; }

  std::vector<Event> TakeEvents();
  static Reaction React(Event event);

 private:
  /**
   * One of the raccoons says something
   */
  struct Line {
    int partner = kPip;
    const char* text = "";
    // The first line that the bear hears awake
    bool wakes_bear = false;
  };

  void SetStage(Stage stage);
  void StartScript(std::vector<Line> script);
  /**
   * @return true if there was a next line
   */
  bool OpenNextLine();
  /**
   * The conversation of the stage is over
   */
  void FinishScript();
  /**
   * A remark in passing, once per stage
   * @param index Of the remark in the stage, in their order
   */
  void Remark(std::size_t index, int partner, const char* text);
  void UpdateRemarks(const Situation& situation);
  void UpdateTime(float time_delta, const Situation& situation);

  Dialog dialog_;
  Stage stage_ = Stage::kIdle;
  float stage_time_ = 0.0f;
  bool completed_ = false;
  float completed_age_ = -1.0f;  // -1: not in this session
  bool bear_woken_ = false;
  std::vector<Line> script_;
  std::size_t next_line_ = 0;
  bool script_started_ = false;
  std::size_t remarks_ = 0;  // said in this stage
  float hour_ = kSleepHour, mist_ = 1.0f;
  float whale_progress_ = 0.0f;
  float stuck_time_ = 0.0f;  // since the whale moved
  std::vector<Event> events_;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_OPENINGQUEST_HPP_
