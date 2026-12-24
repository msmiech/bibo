#include "MusicMix.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "../Util/Math.hpp"

namespace bibo::audio {

namespace {
// The next section is taken over this long before it is played (seconds), and
// the composer begins with the one after it then
const float kTakeAhead = 2.0f;

bool IsFree(const std::unique_ptr<Section>& slot) { return !slot; }
}  // namespace

MusicMix::MusicMix(int sample_rate, bool enabled)
    : sample_rate_(sample_rate), enabled_(enabled) {}

float MusicMix::CrossfadeTime(Track track) {
  // The race does not wait, the places of the island come and go slowly
  return track == Track::kRace || track == Track::kMenu ? 1.0f : 2.5f;
}

void MusicMix::SetTrack(Track track) {
  if (track_.exchange(track, std::memory_order_relaxed) != track) {
    WakeComposer();
  }
}

void MusicMix::SetEnabled(bool enabled) {
  if (enabled_.exchange(enabled, std::memory_order_relaxed) != enabled) {
    WakeComposer();
  }
}

void MusicMix::WakeComposer() {
  work_.fetch_add(1, std::memory_order_release);
  work_.notify_one();
}

void MusicMix::Stop() {
  stopped_.store(true, std::memory_order_relaxed);
  WakeComposer();
}

void MusicMix::RunComposer() {
  while (!stopped_.load(std::memory_order_relaxed)) {
    // Read before looking for work: what comes up meanwhile ends the wait
    const std::uint32_t seen = work_.load(std::memory_order_acquire);
    if (!ComposeNext()) {
      work_.wait(seen, std::memory_order_acquire);
    }
  }
}

std::optional<MusicMix::Order> MusicMix::FindOrder() const {
  if (!enabled_.load(std::memory_order_relaxed)) {
    return std::nullopt;
  }
  const Track track = track_.load(std::memory_order_relaxed);
  Order order;
  order.track = track;
  order.section = taken_ && taken_->track == track
                      ? taken_->section + 1
                      : next_passage_[static_cast<std::size_t>(track)] *
                            kSectionsPerPassage;
  if (ready_ && Order{ready_->track, ready_->index} == order) {
    return std::nullopt;
  }
  return order;
}

bool MusicMix::ComposeNext() {
  std::array<std::unique_ptr<Section>, kMaxPlayed> to_free;
  std::optional<Order> order;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    std::swap(to_free, played_);
    order = FindOrder();
  }
  if (!order) {
    return false;
  }
  auto section = std::make_unique<Section>(
      RenderSection(order->track, order->section, sample_rate_));
  std::lock_guard<std::mutex> lock(mutex_);
  if (FindOrder() == order) {
    std::swap(ready_, section);  // one of another track is not needed any more
  }
  return true;
}

void MusicMix::Exchange() {
  bool work = false;
  {
    // Never waits (the composer only holds the lock for a moment, the next call
    // comes soon)
    std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock()) {
      return;
    }
    for (std::unique_ptr<Section>& section : retired_) {
      if (section) {
        auto free = std::ranges::find_if(played_, IsFree);
        if (free == played_.end()) {
          break;
        }
        *free = std::move(section);
        work = true;
      }
    }
    if (ready_ && ready_->track == track_.load(std::memory_order_relaxed)) {
      const Order order{ready_->track, ready_->index};
      const bool begins = !deck_.in_use || order.track != deck_.track;
      bool take = false;
      if (begins) {
        // One crossfade after the other
        if (!outgoing_.in_use) {
          std::swap(outgoing_, deck_);
          deck_.current = std::move(ready_);
          deck_.position = 0;
          deck_.track = order.track;
          deck_.in_use = true;
          crossfade_ = 0.0f;
          if (!outgoing_.in_use || gain_ == 0.0f) {
            RetireDeck(outgoing_);  // nobody hears it
            crossfade_ = 1.0f;
          }
          take = true;
        }
      } else if (!deck_.current) {
        deck_.current = std::move(ready_);  // it was late
        deck_.position = 0;
        take = true;
      } else if (!deck_.next &&
                 static_cast<float>(deck_.current->frames - deck_.position) <
                     kTakeAhead * static_cast<float>(sample_rate_)) {
        deck_.next = std::move(ready_);
        take = true;
      }
      if (take) {
        taken_ = order;
        next_passage_[static_cast<std::size_t>(order.track)] =
            order.section / kSectionsPerPassage + 1;
        work = true;
      }
    }
  }
  if (work) {
    WakeComposer();
  }
}

void MusicMix::Retire(std::unique_ptr<Section>& section) {
  if (!section) {
    return;
  }
  auto free = std::ranges::find_if(retired_, IsFree);
  if (free != retired_.end()) {
    *free = std::move(section);
  }
  section.reset();  // only if there was no room, which does not happen
}

void MusicMix::RetireDeck(Deck& deck) {
  Retire(deck.current);
  Retire(deck.next);
  Retire(deck.ending);
  deck.position = 0;
  deck.in_use = false;
}

void MusicMix::Advance(Deck& deck, float gain, float& left, float& right) {
  if (deck.ending) {
    const std::vector<float>& samples = deck.ending->samples;
    if (2 * deck.ending_position < samples.size()) {
      left += gain * samples[2 * deck.ending_position];
      right += gain * samples[2 * deck.ending_position + 1];
      ++deck.ending_position;
    } else {
      Retire(deck.ending);
    }
  }
  if (deck.current) {
    const std::vector<float>& samples = deck.current->samples;
    left += gain * samples[2 * deck.position];
    right += gain * samples[2 * deck.position + 1];
    if (++deck.position == deck.current->frames) {
      Retire(deck.ending);
      deck.ending_position = deck.position;
      deck.ending = std::move(deck.current);
      deck.current = std::move(deck.next);
      deck.position = 0;
    }
  }
}

void MusicMix::Mix(float* out, std::size_t frames) {
  Exchange();
  const bool enabled = enabled_.load(std::memory_order_relaxed);
  const bool silent = gain_ == 0.0f;
  if (silent && (!enabled || !deck_.in_use ||
                 deck_.track != track_.load(std::memory_order_relaxed))) {
    // Off, or it has just been switched on and the track that suits the game by
    // now is not ready yet
    std::fill(out, out + 2 * frames, 0.0f);
    return;
  }
  const float target =
      enabled ? kVolume * std::clamp(level_.load(std::memory_order_relaxed),
                                     0.0f, 1.0f)
              : 0.0f;
  const float rate = static_cast<float>(sample_rate_);
  const float gain_step = kVolume / (kFadeTime * rate);
  const float crossfade_step = 1.0f / (CrossfadeTime(deck_.track) * rate);
  for (std::size_t i = 0; i < frames; ++i) {
    gain_ += std::clamp(target - gain_, -gain_step, gain_step);
    float left = 0.0f, right = 0.0f;
    if (outgoing_.in_use) {
      // Both together stay about equally loud
      const float angle = 0.5f * math::kPi * crossfade_;
      Advance(outgoing_, std::cos(angle), left, right);
      Advance(deck_, std::sin(angle), left, right);
      crossfade_ += crossfade_step;
      if (crossfade_ >= 1.0f) {
        crossfade_ = 1.0f;
        RetireDeck(outgoing_);
      }
    } else {
      Advance(deck_, 1.0f, left, right);
    }
    out[2 * i] = gain_ * left;
    out[2 * i + 1] = gain_ * right;
  }
}

}  // namespace bibo::audio
