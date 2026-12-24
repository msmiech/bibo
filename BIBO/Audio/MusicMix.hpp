#ifndef BIBO_AUDIO_MUSICMIX_HPP_
#define BIBO_AUDIO_MUSICMIX_HPP_
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>

#include "Music.hpp"
#include "MusicSynth.hpp"

namespace bibo {
namespace audio {
/**
 * The music as an endless stream: puts the sections of a track together and
 * fades from one track into another. Used by three threads: the game says what
 * to play, the composer synthesizes a section ahead of what is heard
 * (RunComposer), and the audio thread takes the samples (Mix), which never
 * waits, allocates or frees memory. If a section is not ready in time the music
 * pauses until it is.
 *
 * A track begins with a new passage every time it is chosen, so coming back to
 * it does not sound like the last time.
 */
class MusicMix {
 public:
  // Volume of the music besides the sound effects
  static constexpr float kVolume = 0.55f;
  // From silence to the full volume and back (seconds)
  static constexpr float kFadeTime = 0.35f;

  explicit MusicMix(int sample_rate, bool enabled = true);

  // Game thread

  void SetTrack(Track track);
  /**
   * @param level Volume, 0 to 1 (e.g. quieter while the game is paused)
   */
  void SetLevel(float level) { level_.store(level, std::memory_order_relaxed); }
  /**
   * Fades the music in or out. It stands still while it is off, and goes on
   * where it was.
   */
  void SetEnabled(bool enabled);

  // Composer thread

  /**
   * Synthesizes sections when they are needed, until Stop is called
   */
  void RunComposer();
  /**
   * Ends RunComposer (from any thread)
   */
  void Stop();
  /**
   * Synthesizes the section that is needed next
   * @return false if none is needed now
   */
  bool ComposeNext();

  // Audio thread

  /**
   * Writes the next stereo samples
   * @param out 2 * frames samples (left, right, left, ...)
   */
  void Mix(float* out, std::size_t frames);

  /**
   * @return How long it takes to fade into a track (seconds)
   */
  static float CrossfadeTime(Track track);

 private:
  struct Order {
    Track track = Track::kMenu;
    int section = 0;
    bool operator==(const Order&) const = default;
  };
  /**
   * A track that is heard (audio thread only)
   */
  struct Deck {
    std::unique_ptr<Section> current, next;
    std::unique_ptr<Section> ending;  // its tail still sounds
    std::size_t position = 0;         // in current
    std::size_t ending_position = 0;
    Track track = Track::kMenu;
    bool in_use = false;
  };

  /**
   * @return What the composer has to do now (with the lock)
   */
  std::optional<Order> FindOrder() const;
  /**
   * Takes over the section of the composer and gives back the ones that were
   * played, unless the composer holds the lock at the moment
   */
  void Exchange();
  /**
   * Adds the next frame of a deck
   */
  void Advance(Deck& deck, float gain, float& left, float& right);
  /**
   * Keeps a section until it can be given back (freeing it takes too long)
   */
  void Retire(std::unique_ptr<Section>& section);
  void RetireDeck(Deck& deck);
  void WakeComposer();

  const int sample_rate_;
  std::atomic<Track> track_{Track::kMenu};
  std::atomic<float> level_{1.0f};
  std::atomic<bool> enabled_;
  std::atomic<bool> stopped_{false};
  std::atomic<std::uint32_t> work_{0};  // counts the reasons to look for work

  static constexpr std::size_t kMaxPlayed = 8;
  mutable std::mutex mutex_;
  // With the lock:
  std::unique_ptr<Section> ready_;  // for the audio thread
  std::array<std::unique_ptr<Section>, kMaxPlayed> played_;  // to be freed
  // The section that the audio thread took last
  std::optional<Order> taken_;
  std::array<int, kTrackCount> next_passage_{};  // when the track begins again

  // Audio thread only
  Deck deck_, outgoing_;
  std::array<std::unique_ptr<Section>, kMaxPlayed> retired_;
  float gain_ = 0.0f;       // of the music
  float crossfade_ = 1.0f;  // 0 only outgoing_, 1 only deck_
};
}  // namespace audio
}  // namespace bibo

#endif  // BIBO_AUDIO_MUSICMIX_HPP_
