#ifndef BIBO_AUDIO_MUSICSYNTH_HPP_
#define BIBO_AUDIO_MUSICSYNTH_HPP_
#include <cstddef>
#include <vector>

#include "Music.hpp"

namespace bibo {
namespace audio {
// The music is synthesized in sections of half a passage: short enough to be
// ready quickly and to take little memory
inline constexpr int kSectionsPerPassage = 2;
inline constexpr int kSectionBars = kPassageBars / kSectionsPerPassage;

/**
 * 4 bars of a track as stereo samples (left, right, left, ...) between -1 and
 * 1. After its end the notes and echoes that still sound go on (the tail),
 * which are added to the beginning of the next section: the sections of a track
 * follow each other without a gap or a click. The tail ends in silence.
 */
struct Section {
  Track track = Track::kIsland;
  int index = 0;  // in the track, from 0
  int sample_rate = 0;
  std::size_t frames = 0;      // until the next section starts
  std::vector<float> samples;  // with the tail

  std::size_t TotalFrames() const { return samples.size() / 2; }
};

/**
 * Synthesizes a section of a passage (no sound files), the same every time
 */
Section RenderSection(Track track, int index, int sample_rate);
}  // namespace audio
}  // namespace bibo

#endif  // BIBO_AUDIO_MUSICSYNTH_HPP_
