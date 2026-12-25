#ifndef BIBO_SCENE_NOTICES_HPP_
#define BIBO_SCENE_NOTICES_HPP_
#include <deque>
#include <string>
#include <utility>

namespace bibo {
namespace scene {
/**
 * A card on the HUD for a while that tells the player about something, e.g. an
 * achievement or a letter
 */
struct Notice {
  enum class Kind {
    kInfo,   // something to see or to do
    kHoney,  // the honey made the bear stronger
    kAchievement,
    kLetter  // of the captain, the text is long
  };
  Kind kind = Kind::kInfo;
  std::string title, text;

  bool operator==(const Notice&) const = default;
};

/**
 * The cards one after the other: a new one waits until the ones before it were
 * shown, so none is missed. Time only passes for them while the player can read
 * them (not in a conversation, which covers the screen).
 */
class Notices {
 public:
  // How long a card is shown, a letter takes longer to read
  static constexpr float kTime = 4.5f, kLetterTime = 11.0f;
  // The screen is empty for a moment between two cards
  static constexpr float kPause = 0.35f;

  void Push(Notice notice) { waiting_.push_back(std::move(notice)); }
  void Update(float time_delta, bool readable) {
    if (!readable || time_delta <= 0.0f) {
      return;
    }
    time_left_ -= time_delta;
    if (shown_ && time_left_ <= kPause) {
      shown_ = false;
    }
    if (!shown_ && time_left_ <= 0.0f) {
      time_left_ = 0.0f;
      if (!waiting_.empty()) {
        current_ = std::move(waiting_.front());
        waiting_.pop_front();
        shown_ = true;
        time_left_ =
            kPause +
            (current_.kind == Notice::Kind::kLetter ? kLetterTime : kTime);
      }
    }
  }
  void Clear() {
    waiting_.clear();
    shown_ = false;
    time_left_ = 0.0f;
  }
  /**
   * @return The card that is shown now, nullptr if none
   */
  const Notice* GetShown() const { return shown_ ? &current_ : nullptr; }

 private:
  std::deque<Notice> waiting_;
  Notice current_;
  bool shown_ = false;
  float time_left_ = 0.0f;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_NOTICES_HPP_
