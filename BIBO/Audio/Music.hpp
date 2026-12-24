#ifndef BIBO_AUDIO_MUSIC_HPP_
#define BIBO_AUDIO_MUSIC_HPP_
#include <string>
#include <vector>

namespace bibo {
namespace audio {
// Composition: which notes are played, as plain data. MusicSynth.hpp turns them
// into sound.

/**
 * A note of a melody (times in beats)
 */
struct Note {
  float start = 0.0f;
  float length = 0.0f;
  int pitch = 0;  // MIDI note number (60: middle C)
};

/**
 * Reads a melody written as "name:length" per note, e.g. "A4:.5 C5:.5 F5:1 r:1
 * | Bb4:2 ...". The name is the pitch (C to B, # or b, octave) or r for a rest,
 * the length is in beats; | separates bars, which must have 4 beats.
 * @param start Beat of the first note
 * @param error The first error (an unknown note, a bar with a wrong length)
 * @return The notes (without the rests), empty if there is an error
 */
std::vector<Note> ParseMelody(const std::string& text, float start,
                              std::string& error);
/**
 * @return The frequency of a MIDI note number in Hz (A4 = 69 = 440 Hz)
 */
float NoteFrequency(float pitch);

struct Chord {
  int root = 0;            // 0 to 11 (C to B)
  std::vector<int> tones;  // semitones above the root, begins with 0

  bool Contains(int pitch) const;
};
/**
 * Reads the chords of a passage, one word per bar, e.g. "F Dm Gm7 Bb/C7": major
 * (F), minor (Dm) and seventh chords (C7, Gm7, Bbmaj7); two chords with a / in
 * between share the bar.
 * @return Two chords per bar (of 2 beats each), empty if there is an error
 */
std::vector<Chord> ParseChords(const std::string& text, std::string& error);

/**
 * The pieces of the music, chosen by the MusicDirector
 */
enum class Track {
  kMenu,    // main menu: the island tune, relaxed, on a ukulele
  kIsland,  // exploring: the calypso
  kRace,    // the race: fast and driving
  kWater,   // swimming and fishing: calm
  kStones   // at the standing stones: mysterious
};
inline constexpr int kTrackCount = 5;
const char* TrackName(Track track);

enum class Instrument {
  // They play notes
  kSteelDrum,
  kWhistle,
  kFlute,
  kMarimba,
  kKalimba,
  kUkulele,
  kGlockenspiel,
  kBrass,
  kPad,
  kBass,
  // Percussion (the pitch of the drums and the wood block does not belong to
  // the harmony)
  kKick,
  kRim,
  kDrum,
  kWoodBlock,
  kHiHat,
  kOpenHiHat,
  kShaker,
  kSplash,
  // Effects
  kSlideWhistle,
  kSpring,
  kWaves
};
/**
 * @return true if it plays notes that belong to the harmony
 */
bool IsMelodic(Instrument instrument);

/**
 * A note of an instrument in a passage
 */
struct ScoreNote {
  Instrument instrument = Instrument::kSteelDrum;
  float start = 0.0f;     // beats after the start of the passage
  float delay = 0.0f;     // seconds later than that, like a player
  float length = 0.0f;    // beats
  float pitch = 60.0f;    // MIDI note number, may be a little out of tune
  float glide_to = 0.0f;  // slide whistle: the pitch at the end
  float gain = 0.0f;
  float pan = 0.0f;  // -1 left, 0 middle, 1 right
  bool echo = false;
  bool lead = false;  // belongs to the melody
};

/**
 * 8 bars of a track: a theme with its arrangement
 */
struct Passage {
  float beats_per_minute = 0.0f;
  std::vector<Chord> chords;  // two per bar
  std::vector<ScoreNote> notes;
  // Ping-pong echo of the notes with echo
  float echo_beats = 0.75f;
  float echo_feedback = 0.35f;
  float echo_gain = 0.28f;
  // Volume of the track: the tracks are about equally loud (the calm ones a
  // little less), without clipping
  float gain = 1.0f;

  const Chord& ChordAt(float beat) const;
};
inline constexpr int kBeatsPerBar = 4;
inline constexpr int kPassageBars = 8;
inline constexpr int kPassageBeats = kPassageBars * kBeatsPerBar;

/**
 * Composes a passage of a track. A track goes on forever: its themes follow a
 * fixed form, and every passage gets its own arrangement (who plays the melody,
 * the accompaniment, the rhythm, the fill at the end). The same passage is the
 * same every time.
 * @param index 0 for the first passage of the track
 */
Passage ComposePassage(Track track, int index);
/**
 * @return The number of passages until the themes of a track come again (with
 * other arrangements)
 */
int FormLength(Track track);
/**
 * @return true if the pitch belongs to the scale of the track
 */
bool IsInScale(Track track, int pitch);

/**
 * A theme as it is written (for ParseMelody and ParseChords), 8 bars
 */
struct Theme {
  const char* name;
  const char* chords;
  const char* melody;  // may be empty: only the accompaniment plays
  const char* answer;  // a second voice in the rests of the melody, or empty
  bool open_end;       // the melody rests in the last two beats
};
std::vector<Theme> TrackThemes(Track track);
}  // namespace audio
}  // namespace bibo

#endif  // BIBO_AUDIO_MUSIC_HPP_
