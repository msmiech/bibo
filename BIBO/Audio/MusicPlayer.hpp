#ifndef BIBO_AUDIO_MUSICPLAYER_HPP_
#define BIBO_AUDIO_MUSICPLAYER_HPP_
#include <memory>

#include "Music.hpp"
#include "SoundEffects.hpp"

namespace bibo {
namespace audio {
/**
 * Plays the music (MusicMix) and the sound effects on the default audio device
 * (based on miniaudio). The sounds are synthesized by a background thread when
 * the game starts, the music by the same thread a few bars ahead of what is
 * heard. Without an audio device (e.g. on a server) the game runs silently.
 */
class MusicPlayer {
 public:
  /**
   * @param music_enabled See SetEnabled
   */
  explicit MusicPlayer(bool music_enabled = true);
  ~MusicPlayer();
  MusicPlayer(const MusicPlayer&) = delete;
  MusicPlayer& operator=(const MusicPlayer&) = delete;

  /**
   * Fades the music in or out (it stands still while it is off, and goes on
   * where it was)
   */
  void SetEnabled(bool enabled);
  /**
   * Fades into another track, if it is not the one that plays (see
   * MusicDirector)
   * @param level Volume of the music, 0 to 1
   */
  void SetMusic(Track track, float level);
  /**
   * Plays a sound once, on top of the music (ignored while the sounds are not
   * synthesized yet)
   * @param variant See SoundEffectVariants (wraps around)
   * @param volume 0 to 1
   */
  void Play(SoundEffect effect, int variant = 0, float volume = 1.0f);
  /**
   * Switches the sound effects on or off (the music is switched with
   * SetEnabled)
   */
  void SetEffectsEnabled(bool enabled);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}  // namespace audio
}  // namespace bibo

#endif  // BIBO_AUDIO_MUSICPLAYER_HPP_
