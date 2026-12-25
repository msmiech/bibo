#include "Music.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string_view>

namespace bibo::audio {

namespace {
const int kSteps[] = {9, 11, 0, 2, 4, 5, 7};  // A to G, semitones above C

// ---------------------------------------------------------------------------
// The themes. Every bar has 4 beats, every theme 8 bars.
// ---------------------------------------------------------------------------

// Exploring the island (F major): A and A' (another ending), B and B', a call
// with answers, a broad one that begins in minor, and one for the band alone
const Theme kIslandThemes[] = {
    {"A", "F Dm Gm C7 F Bb C7 F",
     "A4:.5 C5:.5 F5:1 E5:.5 F5:.5 A5:1 | G5:.5 F5:.5 D5:1 r:.5 D5:.5 F5:.5 "
     "A5:.5 | Bb5:1 A5:.5 G5:.5 F5:.5 G5:.5 D5:1 | "
     "E5:.5 G5:.5 C6:1.5 Bb5:.5 G5:.5 E5:.5 | F5:.5 A5:.5 C6:.75 A5:.25 F5:1 "
     "C5:1 | D5:.5 F5:.5 Bb5:1 A5:.5 Bb5:.5 D6:1 | "
     "C6:.5 Bb5:.5 G5:.5 E5:.5 C5:.5 D5:.5 E5:.5 G5:.5 | F5:1.5 C5:.5 F5:.5 "
     "r:1.5",
     "", false},
    {"A'", "F Dm Gm C7 F Bb C7 F",
     "A4:.5 C5:.5 F5:1 E5:.5 F5:.5 A5:1 | G5:.5 F5:.5 D5:1 r:.5 D5:.5 F5:.5 "
     "A5:.5 | Bb5:1 A5:.5 G5:.5 F5:.5 G5:.5 D5:1 | "
     "E5:.5 G5:.5 C6:1.5 Bb5:.5 G5:.5 E5:.5 | C6:.5 A5:.5 F5:.75 A5:.25 C6:1 "
     "A5:1 | Bb5:.5 D6:.5 F6:1 D6:.5 Bb5:.5 F5:1 | "
     "E5:.5 G5:.5 Bb5:.5 C6:.5 E6:1 D6:.5 C6:.5 | F6:.75 C6:.25 A5:.5 F5:.5 "
     "r:2",
     "", true},
    {"B", "Bb C Am Dm Gm C7 F F/C7",
     "D5:1.5 C5:.5 Bb4:1 D5:1 | E5:1.5 D5:.5 C5:1 E5:1 | C5:1 E5:1 A5:1.5 "
     "G5:.5 | F5:1 E5:.5 D5:.5 A4:2 | "
     "Bb4:1 D5:1 G5:1 F5:.5 E5:.5 | E5:1 G5:1 C6:1.5 Bb5:.5 | A5:1 G5:.5 "
     "F5:.5 C5:1 A4:1 | F4:.5 A4:.5 C5:.5 F5:.5 r:1 C5:.5 E5:.5",
     "", false},
    {"B'", "Bb C Am Dm Gm C7 F F/C7",
     "D5:1.5 C5:.5 Bb4:1 D5:1 | E5:1.5 D5:.5 C5:1 E5:1 | C5:1 E5:1 A5:1.5 "
     "G5:.5 | F5:1 E5:.5 D5:.5 A4:2 | "
     "Bb4:.5 D5:.5 G5:1 Bb5:1 A5:.5 G5:.5 | G5:.5 E5:.5 C5:1 C6:1.5 Bb5:.5 | "
     "A5:.5 C6:.5 A5:.5 G5:.5 F5:1 A5:1 | F5:.5 A5:.5 C6:.5 F6:.5 r:2",
     "", true},
    {"Call and answer", "F Am Bb C7 F Am Bb/C7 F",
     "C5:.5 C5:.5 r:.5 A4:.5 C5:.5 D5:.5 C5:1 | E5:1 C5:.5 A4:.5 r:2 | "
     "D5:.5 D5:.5 r:.5 Bb4:.5 D5:.5 E5:.5 F5:1 | G5:1 E5:.5 C5:.5 r:2 | "
     "F5:.5 F5:.5 r:.5 C5:.5 F5:.5 G5:.5 A5:1 | C6:1 A5:.5 E5:.5 r:2 | "
     "Bb5:.5 A5:.5 F5:.5 D5:.5 E5:.5 G5:.5 Bb5:1 | A5:.5 G5:.5 F5:1 r:2",
     "r:4 | r:2 E5:.5 C5:.5 A4:.5 C5:.5 | r:4 | r:2 Bb4:.5 C5:.5 E5:.5 G5:.5 | "
     "r:4 | r:2 E5:.5 A5:.5 C6:.5 A5:.5 | r:4 | r:2 C5:.5 F5:.5 A5:.5 C6:.5",
     false},
    {"Broad", "Dm Bb F C Dm Bb Gm/C7 F",
     "D5:1.5 E5:.5 F5:2 | D5:1 F5:1 Bb5:1.5 A5:.5 | A5:1.5 G5:.5 F5:1 C5:1 | "
     "G5:3 r:1 | F5:1.5 E5:.5 D5:1 A5:1 | Bb5:1 A5:.5 G5:.5 F5:2 | "
     "G5:1 Bb5:1 E5:1 G5:1 | F5:2 r:.5 C5:.5 D5:.5 E5:.5",
     "", false},
    {"Band", "F F Bb C7 F Dm Bb/C7 F", "",
     "r:4 | r:2 A5:.5 C6:.5 A5:.5 F5:.5 | r:4 | r:2 E5:.5 G5:.5 Bb5:.5 G5:.5 | "
     "r:4 | r:2 F5:.5 A5:.5 D6:.5 A5:.5 | r:4 | r:4",
     true},
};
enum IslandTheme { kA, kA2, kB, kB2, kCall, kBroad, kBand };

// The main menu (F major): the beginning of A at an easy pace, a second part,
// and the ukulele alone
const Theme kMenuThemes[] = {
    {"Hammock", "F Bb F C7 Dm Bb C7 F",
     "A4:.5 C5:.5 F5:2 r:1 | D5:1 F5:1 Bb4:1 D5:1 | C5:1.5 A4:.5 C5:1 F5:1 | "
     "G5:1 E5:1 C5:1.5 r:.5 | D5:.5 F5:.5 A5:2 r:1 | Bb5:1 A5:.5 G5:.5 F5:1 "
     "D5:1 | E5:1 G5:1 Bb5:1 E5:1 | F5:3 r:1",
     "", false},
    {"Horizon", "Bb C7 Am Dm Gm C7 F F",
     "D5:1.5 C5:.5 Bb4:2 | E5:1.5 D5:.5 C5:2 | E5:1 A5:1 C6:1 A5:1 | "
     "A5:1.5 G5:.5 F5:2 | D5:1 G5:1 Bb5:1 G5:1 | G5:1.5 F5:.5 E5:2 | "
     "C5:1 F5:1 A5:1 G5:.5 F5:.5 | F5:2 r:2",
     "", true},
    {"Strumming", "F Dm Gm C7 F Dm Bb/C7 F", "",
     "r:4 | r:2 A5:.5 F5:.5 D5:1 | r:4 | r:2 G5:.5 E5:.5 C5:1 | "
     "r:4 | r:2 D5:.5 F5:.5 A5:1 | r:4 | r:4",
     true},
};

// The race (C major): a fanfare that is always on the move, a lift into the
// subdominant, a chase in minor, and one for the band alone
const Theme kRaceThemes[] = {
    {"Off we go", "C C F G C Am F/G C",
     "G5:.5 G5:.5 E5:.5 G5:.5 C6:1 G5:1 | E5:.5 G5:.5 C6:.5 B5:.5 G5:1 E5:1 | "
     "A5:.5 A5:.5 F5:.5 A5:.5 C6:1 A5:1 | B5:.5 A5:.5 G5:.5 A5:.5 B5:1 D6:1 | "
     "C6:.5 C6:.5 G5:.5 C6:.5 E6:1 C6:1 | A5:.5 C6:.5 E6:.5 D6:.5 C6:1 A5:1 | "
     "A5:.5 C6:.5 A5:.5 F5:.5 G5:.5 B5:.5 D6:.5 B5:.5 | C6:1 G5:.5 E5:.5 C5:1 "
     "r:1",
     "", false},
    {"Flying", "F G Em Am F G7 C C",
     "C6:1.5 A5:.5 F5:1 A5:1 | B5:1.5 G5:.5 D5:1 G5:1 | B5:1 G5:.5 E5:.5 G5:1 "
     "B5:1 | C6:1.5 B5:.5 A5:2 | A5:.5 C6:.5 F6:1 E6:.5 D6:.5 C6:1 | "
     "B5:.5 D6:.5 G6:1 F6:.5 D6:.5 B5:1 | C6:1 E6:1 G6:1 E6:1 | "
     "C6:.5 G5:.5 E5:.5 G5:.5 C6:1 r:1",
     "", false},
    {"Chase", "Am Am Dm E7 Am F G C",
     "A4:.5 C5:.5 E5:.5 A5:.5 r:.5 A5:.5 G5:.5 E5:.5 | "
     "C5:.5 E5:.5 A5:.5 C6:.5 r:.5 C6:.5 B5:.5 A5:.5 | "
     "D5:.5 F5:.5 A5:.5 D6:.5 r:.5 D6:.5 C6:.5 A5:.5 | B5:1 G#5:1 E5:1 D5:1 | "
     "C5:.5 E5:.5 A5:1 C6:1 E6:1 | F6:1.5 E6:.5 C6:1 A5:1 | "
     "G5:.5 A5:.5 B5:.5 C6:.5 D6:1 G6:1 | E6:1 C6:1 G5:1 r:1",
     "", false},
    {"Sprint", "C C F F G G F/G C", "",
     "r:2 G5:.5 C6:.5 G5:.5 E5:.5 | r:4 | r:2 A5:.5 C6:.5 A5:.5 F5:.5 | r:4 | "
     "r:2 B5:.5 D6:.5 B5:.5 G5:.5 | r:4 | r:4 | C6:.5 G5:.5 E5:.5 G5:.5 C6:1 "
     "r:1",
     false},
};

// Swimming and fishing (B flat major): long notes over seventh chords
const Theme kWaterThemes[] = {
    {"Drifting", "Bbmaj7 Ebmaj7 Bbmaj7 Ebmaj7 Gm7 Cm7 F7 Bb",
     "F5:2 D5:1 F5:1 | G5:3 r:1 | F5:1 D5:1 A4:2 | Bb4:3 r:1 | "
     "D5:1.5 C5:.5 Bb4:1 D5:1 | Eb5:2 G5:2 | F5:1 Eb5:1 C5:1 A4:1 | Bb4:3 r:1",
     "", false},
    {"Ripples", "Ebmaj7 Dm7 Cm7 F7 Ebmaj7 Dm7 Cm7/F7 Bb",
     "Bb5:2 G5:2 | A5:2 F5:1 D5:1 | G5:1.5 F5:.5 Eb5:2 | C5:1 Eb5:1 A5:2 | "
     "G5:1 Bb5:1 D6:2 | C6:1 A5:1 F5:2 | Eb5:1 G5:1 A5:1 C6:1 | Bb5:3 r:1",
     "", false},
    {"Still water", "Gm7 Ebmaj7 Bbmaj7 F Gm7 Ebmaj7 Cm7/F7 Bb", "",
     "r:4 | r:2 D5:1 Bb4:1 | r:4 | r:2 C5:1 A4:1 | r:4 | r:2 G5:1 Eb5:1 | r:4 "
     "| r:4",
     true},
};

// The standing stones (D dorian: minor with a bright sixth, B natural)
const Theme kStonesThemes[] = {
    {"Old stones", "Dm Dm C Dm Dm F G Dm",
     "D5:2 F5:1 E5:1 | A4:3 r:1 | G4:1 C5:1 E5:2 | D5:3 r:1 | A5:2 F5:1 E5:1 | "
     "C5:1 F5:1 A5:2 | B4:1 D5:1 G5:1 F5:1 | D5:3 r:1",
     "", false},
    {"Who goes there", "Dm Em Dm Em F G Am Dm",
     "A4:.5 D5:.5 F5:1 r:2 | B4:.5 E5:.5 G5:1 r:2 | A4:.5 D5:.5 A5:1 r:2 | "
     "G5:.5 E5:.5 B4:1 r:2 | C5:1 A4:1 F5:2 | D5:1 B4:1 G5:2 | E5:2 C5:1 A4:1 "
     "| D5:3 r:1",
     "r:4 | r:4 | r:4 | r:2 E5:.5 G5:.5 B5:1 | r:4 | r:4 | r:4 | r:4", false},
    {"Mist", "Dm C Dm G Dm C Am Dm", "",
     "r:4 | r:2 G4:1 E4:1 | r:4 | r:2 B4:1 D5:1 | r:4 | r:2 E5:1 C5:1 | r:4 | "
     "r:4",
     true},
};

// ---------------------------------------------------------------------------
// The band
// ---------------------------------------------------------------------------

/**
 * Random choices, the same every time for the same passage
 */
class Dice {
 public:
  Dice(Track track, int passage)
      : state_(((static_cast<std::uint32_t>(track) + 1u) * 2654435761u) ^
               ((static_cast<std::uint32_t>(passage) + 1u) * 0x85EBCA6Bu)) {
    for (int i = 0; i < 4; ++i) {
      Next();
    }
  }
  /**
   * @return 0 to sides - 1
   */
  int Roll(int sides) {
    return static_cast<int>((Next() >> 8) % static_cast<std::uint32_t>(sides));
  }
  /**
   * @return 0 to 1
   */
  float Uniform() {
    return static_cast<float>(Next() >> 8) * (1.0f / 16777216.0f);
  }

 private:
  std::uint32_t Next() {
    state_ += 0x9E3779B9u;
    std::uint32_t z = state_;
    z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13)) * 0xC2B2AE35u;
    return z ^ (z >> 16);
  }
  std::uint32_t state_;
};

enum class BassTone { kRoot, kFifth, kOctave, kThird };
struct BassStep {
  float beat, length;
  BassTone tone;
  float gain;
};
using enum BassTone;
// One bar each
const std::vector<BassStep> kCalypsoBass = {{0.0f, 1.2f, kRoot, 1.0f},
                                            {1.5f, 0.4f, kRoot, 0.7f},
                                            {2.0f, 0.9f, kFifth, 0.9f},
                                            {3.0f, 0.4f, kOctave, 0.7f},
                                            {3.5f, 0.4f, kFifth, 0.7f}};
const std::vector<BassStep> kLilting = {{0.0f, 1.4f, kRoot, 1.0f},
                                        {1.5f, 0.45f, kThird, 0.75f},
                                        {2.0f, 0.4f, kFifth, 0.85f},
                                        {2.5f, 0.9f, kOctave, 0.8f},
                                        {3.5f, 0.4f, kFifth, 0.7f}};
const std::vector<BassStep> kHalfTimeBass = {{0.0f, 1.8f, kRoot, 1.0f},
                                             {2.0f, 1.3f, kFifth, 0.85f},
                                             {3.5f, 0.4f, kFifth, 0.55f}};
const std::vector<BassStep> kRunningBass = {
    {0.0f, 0.45f, kRoot, 1.0f},  {0.5f, 0.3f, kOctave, 0.6f},
    {1.0f, 0.45f, kFifth, 0.8f}, {1.5f, 0.3f, kOctave, 0.6f},
    {2.0f, 0.45f, kRoot, 0.95f}, {2.5f, 0.3f, kOctave, 0.6f},
    {3.0f, 0.45f, kThird, 0.8f}, {3.5f, 0.3f, kFifth, 0.7f}};
const std::vector<BassStep> kSocaBass = {
    {0.0f, 0.65f, kRoot, 1.0f},    {0.75f, 0.6f, kRoot, 0.75f},
    {1.5f, 0.45f, kFifth, 0.85f},  {2.0f, 0.65f, kRoot, 0.95f},
    {2.75f, 0.6f, kOctave, 0.75f}, {3.5f, 0.4f, kFifth, 0.8f}};
const std::vector<BassStep> kLongBass = {{0.0f, 3.4f, kRoot, 1.0f}};
const std::vector<BassStep> kFloatingBass = {{0.0f, 2.3f, kRoot, 1.0f},
                                             {2.5f, 1.3f, kFifth, 0.7f}};

/**
 * Writes the notes of a passage: every function adds an instrument that follows
 * the chords of the theme
 */
class Arranger {
 public:
  Arranger(Track track, int index, const Theme& theme, float beats_per_minute)
      : dice(track, index), theme(theme) {
    // The themes are checked by the tests (TrackThemes)
    std::string error;
    passage.beats_per_minute = beats_per_minute;
    passage.chords = ParseChords(theme.chords, error);
  }

  void Add(Instrument instrument, float start, float length, float pitch,
           float gain, float pan) {
    ScoreNote note;
    note.instrument = instrument;
    note.start = start;
    note.length = length;
    note.pitch = pitch;
    // Nobody plays every note exactly on time and equally loud
    note.delay = 0.006f * dice.Uniform();
    note.gain = gain * (0.92f + 0.16f * dice.Uniform());
    note.pan = pan;
    passage.notes.push_back(note);
  }

  /**
   * Plays the melody of the theme (or its answer)
   */
  void Melody(const char* text, Instrument instrument, int transpose,
              float gain, float pan) {
    for (const Note& note : Read(text)) {
      AddLead(instrument, note, note.pitch + transpose, gain, pan);
    }
  }
  /**
   * A second voice below the melody, on the notes of the chords
   */
  void Harmony(const char* text, Instrument instrument, float gain, float pan) {
    for (const Note& note : Read(text)) {
      const Chord& chord = passage.ChordAt(note.start);
      int pitch = note.pitch - 3;
      while (!chord.Contains(pitch)) {
        --pitch;
      }
      AddLead(instrument, note, pitch, gain, pan);
    }
  }

  void Bass(const std::vector<BassStep>& pattern, float gain) {
    for (int bar = 0; bar < kPassageBars; ++bar) {
      const float first = static_cast<float>(bar * kBeatsPerBar);
      bool split =
          passage.ChordAt(first).root != passage.ChordAt(first + 2).root;
      bool changed = false;
      for (const BassStep& step : pattern) {
        const Chord& chord = passage.ChordAt(first + step.beat);
        BassTone tone = step.tone;
        if (split && step.beat >= 2.0f && !changed) {
          tone = kRoot;  // the new chord begins with its root
          changed = true;
        }
        int pitch = 36 + chord.root;  // C2 to B2
        switch (tone) {
          case kRoot:
            break;
          case kThird:
            pitch += chord.tones[1];
            break;
          case kFifth:
            pitch += chord.tones[2];
            break;
          case kOctave:
            pitch += 12;
            break;
        }
        Add(Instrument::kBass, first + step.beat, step.length,
            static_cast<float>(pitch), gain * step.gain, 0.0f);
      }
    }
  }

  /**
   * Chords in a rhythm
   * @param rhythm 16 steps per bar, see Volume
   * @param strum Seconds from one string to the next
   */
  void Chords(Instrument instrument, std::string_view rhythm, int center,
              float length, float gain, float pan, float strum = 0.0f) {
    ForEachStep(rhythm, 0, kPassageBeats, [&](float beat, float volume) {
      float delay = 0.0f;
      for (int pitch : Voicing(passage.ChordAt(beat), center)) {
        Add(instrument, beat, length, static_cast<float>(pitch), gain * volume,
            pan);
        passage.notes.back().delay += delay;
        delay += strum;
      }
    });
  }

  /**
   * The notes of the chords one after the other
   * @param order Digits: 0 to 2 the notes of the chord from below, 3 to 5 an
   * octave higher; '.' is a rest
   * @param step Beats from one note to the next
   */
  void Arpeggio(Instrument instrument, std::string_view order, float step,
                int center, float gain, float pan, bool echo = false) {
    int count = static_cast<int>(std::lround(kPassageBeats / step));
    for (int i = 0; i < count; ++i) {
      char digit = order[static_cast<std::size_t>(i) % order.size()];
      if (digit == '.') {
        continue;
      }
      float beat = static_cast<float>(i) * step;
      int tone = digit - '0';
      int pitch = Voicing(passage.ChordAt(beat),
                          center)[static_cast<std::size_t>(tone % 3)] +
                  12 * (tone / 3);
      Add(instrument, beat, step, static_cast<float>(pitch),
          gain * (i % 2 == 0 ? 1.0f : 0.8f), pan);
      passage.notes.back().echo = echo;
    }
  }

  /**
   * Long chords, wide in the stereo image: every note twice, a little out of
   * tune
   */
  void Pad(int center, float gain) {
    for (std::size_t half = 0; half < passage.chords.size(); ++half) {
      const Chord& chord = passage.chords[half];
      bool goes_on =
          half % 2 == 1 && passage.chords[half - 1].root == chord.root;
      if (goes_on) {
        continue;
      }
      bool whole_bar =
          half % 2 == 0 && passage.chords[half + 1].root == chord.root;
      for (int pitch : Voicing(chord, center)) {
        for (float side : {-1.0f, 1.0f}) {
          Add(Instrument::kPad, 2.0f * static_cast<float>(half),
              whole_bar ? 4.0f : 2.0f, static_cast<float>(pitch) + 0.04f * side,
              gain, 0.8f * side);
        }
      }
    }
  }

  /**
   * @param rhythm 16 steps per bar (or several bars, one after the other)
   * @param last_beat Is silent from there on
   */
  void Percussion(Instrument instrument, std::string_view rhythm, float gain,
                  float pan, float pitch = 60.0f, int first_beat = 0,
                  int last_beat = kPassageBeats) {
    ForEachStep(rhythm, first_beat, last_beat, [&](float beat, float volume) {
      Add(instrument, beat, 0.25f, pitch, gain * volume, pan);
    });
  }

  /**
   * The drummer leads into the next passage with the last two beats
   */
  void Fill(int kind, float gain) {
    const float first = static_cast<float>(kPassageBeats - 2);
    for (int i = 0; i < 8; ++i) {
      float beat = first + 0.25f * static_cast<float>(i);
      float louder = 0.6f + 0.05f * static_cast<float>(i);
      switch (kind % 3) {
        case 0:  // down the drums
          Add(Instrument::kDrum, beat, 0.25f,
              64.0f - 3.0f * static_cast<float>(i / 2), gain * louder,
              0.5f - 0.13f * static_cast<float>(i));
          break;
        case 1:  // rim shots that get closer
          if (i == 0 || i == 3 || i >= 5) {
            Add(Instrument::kRim, beat, 0.25f, 60.0f, 0.8f * gain * louder,
                0.1f);
          }
          break;
        default:  // question and answer of a high and a low drum
          if (i != 3 && i != 7) {
            Add(Instrument::kDrum, beat, 0.25f, i < 4 ? 62.0f : 55.0f,
                gain * louder, i < 4 ? 0.4f : -0.3f);
          }
          break;
      }
    }
  }

  /**
   * Slapstick in the rest at the end of a theme
   */
  void Joke(int kind) {
    const float rest = static_cast<float>(kPassageBeats - 2);
    switch (kind % 4) {
      case 0:
        Slide(rest + 0.5f, 1.0f, 71.0f, 90.0f, 0.15f);  // up
        break;
      case 1:
        Add(Instrument::kSpring, rest, 2.0f, 57.0f, 0.2f, -0.2f);  // boing
        break;
      case 2:  // tok tok tok
        for (int i = 0; i < 3; ++i) {
          Add(Instrument::kWoodBlock, rest + static_cast<float>(i) / 3.0f,
              0.25f, 86.0f + 3.0f * static_cast<float>(i), 0.18f, -0.4f);
        }
        break;
      default:
        Slide(rest, 0.75f, 89.0f, 71.0f, 0.14f);          // down
        Slide(rest + 0.75f, 1.25f, 71.0f, 92.0f, 0.14f);  // and up again
        break;
    }
  }
  /**
   * Single notes of the chords here and there, from all sides
   * @param lowest The C below them
   */
  void Sprinkle(Instrument instrument, int count, int lowest, float gain) {
    for (int i = 0; i < count; ++i) {
      float beat = 0.5f * static_cast<float>(dice.Roll(2 * kPassageBeats - 2));
      const Chord& chord = passage.ChordAt(beat);
      int tone = chord.tones[static_cast<std::size_t>(dice.Roll(3))];
      Add(instrument, beat, 1.0f,
          static_cast<float>(lowest + chord.root + tone), gain,
          0.7f - 1.4f * dice.Uniform());
      passage.notes.back().echo = true;
    }
  }
  void Slide(float start, float length, float from, float to, float gain) {
    Add(Instrument::kSlideWhistle, start, length, from, gain, 0.25f);
    passage.notes.back().glide_to = to;
    passage.notes.back().echo = true;
  }

  Passage passage;
  Dice dice;
  const Theme& theme;

 private:
  static std::vector<Note> Read(const char* text) {
    std::string error;
    return ParseMelody(text, 0.0f, error);
  }

  void AddLead(Instrument instrument, const Note& note, int pitch, float gain,
               float pan) {
    bool on_beat = note.start == std::floor(note.start);
    Add(instrument, note.start, note.length, static_cast<float>(pitch),
        gain * (on_beat ? 1.0f : 0.88f), pan);
    passage.notes.back().echo = true;
    passage.notes.back().lead = true;
  }

  /**
   * @return Three notes of the chord around a pitch, from below. A seventh
   * chord goes without its root, which the bass plays.
   */
  static std::array<int, 3> Voicing(const Chord& chord, int center) {
    std::array<int, 3> pitches{};
    std::size_t skipped = chord.tones.size() - pitches.size();
    for (std::size_t i = 0; i < pitches.size(); ++i) {
      int tone = chord.root + chord.tones[skipped + i];
      int lowest = center - 6;
      pitches[i] = lowest + ((tone - lowest) % 12 + 12) % 12;
    }
    std::ranges::sort(pitches);
    return pitches;
  }

  /**
   * X loud, x medium, o quiet, anything else is a rest
   */
  static float Volume(char step) {
    return step == 'X' ? 1.0f : step == 'x' ? 0.6f : step == 'o' ? 0.35f : 0.0f;
  }

  template <typename Play>
  static void ForEachStep(std::string_view rhythm, int first_beat,
                          int last_beat, Play play) {
    for (int step = first_beat * 4; step < last_beat * 4; ++step) {
      float volume =
          Volume(rhythm[static_cast<std::size_t>(step) % rhythm.size()]);
      if (volume > 0.0f) {
        play(0.25f * static_cast<float>(step), volume);
      }
    }
  }
};

// Rhythms (16 steps per bar)
const std::string_view kOffbeats = "..x...x...x...x.";
const std::string_view kClave = "x..x..x...x.x...";

// ---------------------------------------------------------------------------
// The tracks
// ---------------------------------------------------------------------------

/**
 * A passage in the form of a track
 */
struct FormStep {
  int theme;
  int lead;    // who plays the melody, moves on by one with every repetition
  int energy;  // 0 calm to 3 everybody
};
const FormStep kIslandForm[] = {
    {kA, 0, 2},    {kA2, 0, 3}, {kB, 1, 2},   {kB2, 0, 3},    {kBand, 0, 1},
    {kCall, 0, 2}, {kA, 2, 1},  {kA2, 1, 3},  {kBroad, 2, 0}, {kB, 0, 2},
    {kCall, 1, 2}, {kB2, 1, 3}, {kBand, 0, 2}};
const FormStep kMenuForm[] = {
    {0, 0, 1}, {1, 1, 1}, {0, 1, 2}, {2, 0, 0}, {1, 0, 2}};
const FormStep kRaceForm[] = {{0, 0, 2}, {0, 1, 3}, {1, 0, 3}, {2, 1, 2},
                              {0, 0, 3}, {3, 0, 1}, {1, 1, 3}, {2, 0, 3}};
const FormStep kWaterForm[] = {{0, 0, 1}, {2, 0, 0}, {1, 0, 1},
                               {0, 1, 1}, {1, 1, 1}, {2, 0, 0}};
const FormStep kStonesForm[] = {{2, 0, 0}, {0, 0, 1}, {1, 1, 1}, {0, 1, 1}};

template <std::size_t Size>
const FormStep& StepOf(const FormStep (&form)[Size], int index) {
  return form[static_cast<std::size_t>(index) % Size];
}

/**
 * Calypso: a steel drum, a whistle or a flute over marimba, bass and percussion
 */
Passage ComposeIsland(int index) {
  const FormStep& step = StepOf(kIslandForm, index);
  const int round = index / static_cast<int>(std::size(kIslandForm));
  Arranger band(Track::kIsland, index, kIslandThemes[step.theme], 136.0f);
  Dice& dice = band.dice;
  const Theme& theme = band.theme;
  const int energy = step.energy;

  // The melody, with a second voice when everybody plays
  switch ((step.lead + round) % 3) {
    case 0:
      band.Melody(theme.melody, Instrument::kSteelDrum, 0, 0.36f, 0.15f);
      if (energy >= 3) {
        if (dice.Roll(2) == 0) {
          band.Harmony(theme.melody, Instrument::kSteelDrum, 0.17f, -0.3f);
        } else {
          band.Melody(theme.melody, Instrument::kWhistle, 0, 0.10f, -0.3f);
        }
      }
      band.Melody(theme.answer, Instrument::kWhistle, 0, 0.2f, -0.35f);
      break;
    case 1:
      band.Melody(theme.melody, Instrument::kWhistle, 0, 0.24f, -0.1f);
      if (energy >= 3) {
        band.Harmony(theme.melody, Instrument::kSteelDrum, 0.22f, 0.35f);
      }
      band.Melody(theme.answer, Instrument::kSteelDrum, 0, 0.3f, 0.35f);
      break;
    default:
      band.Melody(theme.melody, Instrument::kFlute, 0, 0.25f, 0.1f);
      if (energy >= 3) {
        band.Harmony(theme.melody, Instrument::kMarimba, 0.22f, -0.35f);
      }
      band.Melody(theme.answer, Instrument::kMarimba, 0, 0.28f, -0.35f);
      break;
  }

  // Bass
  const std::vector<BassStep>* const bass[] = {&kCalypsoBass, &kLilting};
  band.Bass(energy == 0 ? kHalfTimeBass : *bass[dice.Roll(2)], 0.31f);

  // Marimba and ukulele: chords on the offbeats, arpeggios, or both
  const int chords = energy == 0 ? 1 : dice.Roll(3);
  if (chords != 1) {
    band.Chords(Instrument::kMarimba, kOffbeats, 61, 0.5f, 0.15f, -0.65f);
  }
  if (chords != 0) {
    const std::string_view arpeggios[] = {"01234212", "02132431", "0.12.321"};
    band.Arpeggio(Instrument::kMarimba, arpeggios[dice.Roll(3)], 0.5f, 61,
                  energy == 0 ? 0.1f : 0.085f, 0.65f);
  }
  if (energy == 0 || dice.Roll(2) == 0) {
    const std::string_view strums[] = {"..x..ox...x..ox.", "x.o.x.oxx.o.x.ox"};
    band.Chords(Instrument::kUkulele, strums[dice.Roll(2)], 65, 0.4f, 0.1f,
                0.45f, 0.012f);
  }

  if (energy == 0) {
    band.Sprinkle(Instrument::kGlockenspiel, 5, 72, 0.07f);
  }

  // Percussion, with room for a fill at the end
  const bool fill = energy >= 1 && dice.Roll(4) != 0;
  const int last = fill ? kPassageBeats - 2 : kPassageBeats;
  const std::string_view shakers[] = {"ooxoooxoooxoooxo", "x.oox.oox.oox.oo"};
  band.Percussion(Instrument::kShaker, shakers[dice.Roll(2)], 0.2f, -0.5f);
  if (energy >= 1) {
    const std::string_view kicks[] = {"X.....x.X.....x.", "X.....x.X..x..x."};
    band.Percussion(Instrument::kKick, kicks[dice.Roll(2)], 0.38f, 0.0f, 60.0f,
                    0, last);
    band.Percussion(Instrument::kHiHat, "o.x.o.x.o.x.o.x.", 0.3f, 0.5f);
  }
  if (energy >= 2) {
    const std::string_view rims[] = {"....X.......X...", "....X.......X..o",
                                     "...x..x....x..x."};
    band.Percussion(Instrument::kRim, rims[dice.Roll(3)], 0.27f, 0.1f, 60.0f, 0,
                    last);
  }
  // The congas come and go, and play alone with the band
  const bool band_only = step.theme == kBand;
  if (energy == 0 || band_only || dice.Roll(2) == 0) {
    const float gain = band_only ? 0.3f : 0.2f;
    band.Percussion(Instrument::kDrum, "......x.......xx................", gain,
                    -0.35f, 55.0f, 0, last);
    band.Percussion(Instrument::kDrum, "..o...........o...x.x.....x.x.xx", gain,
                    -0.15f, 60.0f, 0, last);
  }
  if (band_only || dice.Roll(3) == 0) {
    band.Percussion(Instrument::kWoodBlock, kClave, 0.14f, 0.5f, 84.0f);
  }
  if (energy >= 3) {
    band.Add(Instrument::kSplash, 0.0f, 4.0f, 60.0f, 0.13f, 0.3f);
  }
  if (fill) {
    band.Fill(dice.Roll(3), 0.28f);
  }
  if (theme.open_end) {
    band.Joke(dice.Roll(4));
  }
  band.passage.gain = 0.8f;
  return std::move(band.passage);
}

/**
 * A lazy version of the island tune: ukulele, whistle and marimba
 */
Passage ComposeMenu(int index) {
  const FormStep& step = StepOf(kMenuForm, index);
  const int round = index / static_cast<int>(std::size(kMenuForm));
  Arranger band(Track::kMenu, index, kMenuThemes[step.theme], 100.0f);
  Dice& dice = band.dice;
  const Theme& theme = band.theme;

  if ((step.lead + round) % 2 == 0) {
    band.Melody(theme.melody, Instrument::kWhistle, 0, 0.21f, -0.1f);
    band.Melody(theme.answer, Instrument::kMarimba, 0, 0.25f, 0.4f);
  } else {
    band.Melody(theme.melody, Instrument::kMarimba, 0, 0.34f, 0.1f);
    band.Harmony(theme.melody, Instrument::kMarimba, 0.16f, 0.35f);
    band.Melody(theme.answer, Instrument::kWhistle, 0, 0.17f, -0.3f);
  }
  const std::string_view strums[] = {"X...x.o...o.x.o.", "X...x.ox..x.x.ox",
                                     "X..o..x.X...x.o."};
  band.Chords(Instrument::kUkulele, strums[dice.Roll(3)], 65, 0.9f, 0.13f,
              -0.35f, 0.016f);
  band.Bass(step.energy == 0 ? kLongBass : kHalfTimeBass, 0.3f);
  band.Sprinkle(Instrument::kMarimba, 4, 60, 0.13f);
  if (dice.Roll(2) == 0) {
    band.Arpeggio(Instrument::kGlockenspiel, "....5.4.....4.3.", 0.5f, 73,
                  0.08f, 0.55f, true);
  }
  if (step.energy >= 1) {
    band.Percussion(Instrument::kShaker, "o.x.o.x.o.x.o.xo", 0.18f, 0.5f);
    band.Percussion(Instrument::kDrum, "x.........x.....", 0.2f, -0.1f, 48.0f);
  }
  if (step.energy >= 2) {
    band.Percussion(Instrument::kRim, "....x.......x...", 0.15f, 0.15f);
    band.Percussion(Instrument::kDrum, "......o.......xo", 0.14f, -0.4f, 60.0f);
  }
  if (theme.open_end && dice.Roll(2) == 0) {
    band.Joke(dice.Roll(3));
  }
  band.passage.gain = 1.0f;
  return std::move(band.passage);
}

/**
 * The race: soca with brass
 */
Passage ComposeRace(int index) {
  const FormStep& step = StepOf(kRaceForm, index);
  const int round = index / static_cast<int>(std::size(kRaceForm));
  Arranger band(Track::kRace, index, kRaceThemes[step.theme], 162.0f);
  Dice& dice = band.dice;
  const Theme& theme = band.theme;
  const int energy = step.energy;

  if ((step.lead + round) % 2 == 0) {
    band.Melody(theme.melody, Instrument::kSteelDrum, 0, 0.36f, 0.1f);
    if (energy >= 3) {
      band.Harmony(theme.melody, Instrument::kBrass, 0.1f, -0.35f);
    }
    band.Melody(theme.answer, Instrument::kBrass, 0, 0.16f, -0.2f);
  } else {
    band.Melody(theme.melody, Instrument::kBrass, 0, 0.2f, -0.1f);
    if (energy >= 3) {
      band.Harmony(theme.melody, Instrument::kSteelDrum, 0.2f, 0.35f);
    }
    band.Melody(theme.answer, Instrument::kSteelDrum, 0, 0.32f, 0.2f);
  }
  band.Bass(dice.Roll(2) == 0 ? kRunningBass : kSocaBass, 0.3f);
  band.Sprinkle(Instrument::kGlockenspiel, 5, 84, 0.07f);  // sparks

  const int chords = dice.Roll(3);
  if (chords != 0) {
    band.Chords(Instrument::kMarimba, kOffbeats, 62, 0.4f, 0.155f, -0.65f);
  }
  if (chords != 1) {
    band.Arpeggio(Instrument::kMarimba, "01230123", 0.5f, 62, 0.095f, 0.65f);
  }
  if (energy >= 3 && dice.Roll(2) == 0) {
    band.Chords(Instrument::kBrass, "......x.........", 62, 0.5f, 0.06f, 0.45f);
  }

  const bool fill = dice.Roll(4) != 0;
  const int last = fill ? kPassageBeats - 2 : kPassageBeats;
  band.Percussion(Instrument::kKick, "X...x...X...x...", 0.38f, 0.0f, 60.0f, 0,
                  last);
  const std::string_view rims[] = {"...x..x....x..x.", "...X..x....X..xo"};
  band.Percussion(Instrument::kRim, rims[dice.Roll(2)],
                  energy >= 2 ? 0.29f : 0.21f, 0.1f, 60.0f, 0, last);
  band.Percussion(Instrument::kHiHat, "o...o...o...o...", 0.28f, 0.5f);
  band.Percussion(Instrument::kOpenHiHat, "..x...x...x...x.", 0.2f, 0.5f);
  band.Percussion(Instrument::kShaker, "xoooxoooxoooxooo", 0.2f, -0.5f);
  if (energy == 1 || dice.Roll(2) == 0) {
    band.Percussion(Instrument::kDrum, "x..x..x...x.xx..", 0.21f, -0.35f, 62.0f,
                    0, last);
  }
  if (dice.Roll(3) == 0) {
    band.Percussion(Instrument::kWoodBlock, kClave, 0.14f, 0.5f, 88.0f);
  }
  if (energy >= 3) {
    band.Add(Instrument::kSplash, 0.0f, 4.0f, 60.0f, 0.14f, 0.3f);
  }
  if (fill) {
    band.Fill(dice.Roll(3), 0.3f);
  }
  band.passage.echo_gain = 0.2f;
  band.passage.gain = 0.8f;
  return std::move(band.passage);
}

/**
 * Swimming and fishing: a flute over long chords, with the sea
 */
Passage ComposeWater(int index) {
  const FormStep& step = StepOf(kWaterForm, index);
  const int round = index / static_cast<int>(std::size(kWaterForm));
  Arranger band(Track::kWater, index, kWaterThemes[step.theme], 80.0f);
  Dice& dice = band.dice;
  const Theme& theme = band.theme;

  if ((step.lead + round) % 2 == 0) {
    band.Melody(theme.melody, Instrument::kFlute, 0, 0.24f, 0.0f);
  } else {
    band.Melody(theme.melody, Instrument::kKalimba, 0, 0.34f, 0.1f);
    band.Harmony(theme.melody, Instrument::kKalimba, 0.15f, -0.2f);
  }
  band.Melody(theme.answer, Instrument::kGlockenspiel, 12, 0.13f, 0.3f);
  band.Pad(60, 0.055f);
  band.Bass(dice.Roll(2) == 0 ? kLongBass : kFloatingBass, 0.26f);
  const std::string_view arpeggios[] = {"01243421", "0.2.3.4.", "02142342"};
  band.Arpeggio(Instrument::kKalimba, arpeggios[dice.Roll(3)], 0.5f, 62, 0.1f,
                -0.4f, true);
  band.Sprinkle(Instrument::kGlockenspiel, 6, 84, 0.06f);  // drops of water
  // Waves roll in from both sides
  for (int i = 0; i < 4; ++i) {
    band.Add(Instrument::kWaves, 8.0f * static_cast<float>(i) + dice.Uniform(),
             6.5f, 60.0f, 0.5f, i % 2 == 0 ? -0.6f : 0.6f);
  }
  if (step.energy >= 1 && dice.Roll(2) == 0) {
    band.Percussion(Instrument::kShaker, "....o.......o.o.", 0.18f, 0.5f);
    band.Percussion(Instrument::kDrum, "o.........o.....", 0.15f, -0.2f, 50.0f);
  }
  band.passage.echo_feedback = 0.45f;
  band.passage.echo_gain = 0.36f;
  band.passage.gain = 0.8f;
  return std::move(band.passage);
}

/**
 * The standing stones: a lonely tune over a drone, with footsteps
 */
Passage ComposeStones(int index) {
  const FormStep& step = StepOf(kStonesForm, index);
  const int round = index / static_cast<int>(std::size(kStonesForm));
  Arranger band(Track::kStones, index, kStonesThemes[step.theme], 84.0f);
  Dice& dice = band.dice;
  const Theme& theme = band.theme;

  if ((step.lead + round) % 2 == 0) {
    band.Melody(theme.melody, Instrument::kWhistle, 0, 0.17f, 0.2f);
    band.Melody(theme.answer, Instrument::kKalimba, 0, 0.28f, -0.4f);
  } else {
    band.Melody(theme.melody, Instrument::kKalimba, 0, 0.36f, -0.1f);
    band.Melody(theme.answer, Instrument::kFlute, 0, 0.17f, 0.4f);
  }
  band.Pad(57, 0.05f);
  band.Bass(kLongBass, 0.28f);
  const std::string_view ostinatos[] = {"02120212", "0.120.12", "0212.212"};
  band.Arpeggio(Instrument::kMarimba, ostinatos[dice.Roll(3)], 0.5f, 57, 0.1f,
                0.45f, true);
  band.Percussion(Instrument::kDrum, "X.....x.........", 0.3f, 0.0f, 41.0f);
  band.Percussion(Instrument::kShaker, "............o.o.", 0.2f, -0.5f);
  band.Sprinkle(Instrument::kGlockenspiel, 3, 72, 0.05f);  // distant bells
  // Somebody tiptoes past
  if (dice.Roll(2) == 0) {
    int first = 4 * dice.Roll(5) + 8;
    band.Percussion(Instrument::kWoodBlock, "x...o...", 0.14f, -0.6f, 76.0f,
                    first, first + 8);
  }
  // The wind between the stones
  for (int i = 0; i < 2; ++i) {
    band.Add(Instrument::kWaves, 16.0f * static_cast<float>(i) + 2.0f, 9.0f,
             60.0f, 0.4f, i % 2 == 0 ? 0.7f : -0.7f);
  }
  if (theme.open_end && dice.Roll(2) == 0) {
    band.Slide(29.0f, 2.5f, 74.0f, 69.0f, 0.06f);  // uh-oh
  }
  band.passage.echo_feedback = 0.5f;
  band.passage.echo_gain = 0.4f;
  band.passage.gain = 0.85f;
  return std::move(band.passage);
}
}  // namespace

const char* TrackName(Track track) {
  const char* const names[kTrackCount] = {"menu", "island", "race", "water",
                                          "stones"};
  return names[static_cast<int>(track)];
}

bool IsMelodic(Instrument instrument) {
  return instrument <= Instrument::kBass;
}

bool Chord::Contains(int pitch) const {
  int interval = ((pitch - root) % 12 + 12) % 12;
  return std::ranges::find(tones, interval) != tones.end();
}

const Chord& Passage::ChordAt(float beat) const {
  int half_bar = static_cast<int>(beat / 2.0f);
  return chords[static_cast<std::size_t>(
      std::clamp(half_bar, 0, static_cast<int>(chords.size()) - 1))];
}

float NoteFrequency(float pitch) {
  return 440.0f * std::pow(2.0f, (pitch - 69.0f) / 12.0f);
}

std::vector<Note> ParseMelody(const std::string& text, float start,
                              std::string& error) {
  std::vector<Note> notes;
  std::istringstream words(text);
  std::string word;
  float beat = start, bar_start = start;
  int bar = 1;
  auto end_bar = [&]() {
    if (std::abs(beat - bar_start - kBeatsPerBar) > 1e-3f) {
      error = "bar " + std::to_string(bar) + " has " +
              std::to_string(beat - bar_start) + " beats instead of 4";
      return false;
    }
    bar_start = beat;
    ++bar;
    return true;
  };
  while (words >> word) {
    if (word == "|") {
      if (!end_bar()) {
        return {};
      }
      continue;
    }
    std::size_t colon = word.find(':');
    float length = 0.0f;
    if (colon == std::string::npos || colon == 0 ||
        !(std::istringstream(word.substr(colon + 1)) >> length) ||
        length <= 0.0f) {
      error = "\"" + word + "\" is not name:length";
      return {};
    }
    std::string name = word.substr(0, colon);
    if (name != "r") {
      char letter =
          static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
      std::size_t next = 1;
      int accidental = 0;
      if (next < name.size() && (name[next] == '#' || name[next] == 'b')) {
        accidental = name[next] == '#' ? 1 : -1;
        ++next;
      }
      int octave = 0;
      if (letter < 'A' || letter > 'G' || next >= name.size() ||
          !(std::istringstream(name.substr(next)) >> octave)) {
        error = "unknown note \"" + name + "\"";
        return {};
      }
      notes.push_back({beat, length,
                       12 * (octave + 1) + kSteps[letter - 'A'] + accidental});
    }
    beat += length;
  }
  if (beat > bar_start + 1e-3f && !end_bar()) {
    return {};
  }
  return notes;
}

std::vector<Chord> ParseChords(const std::string& text, std::string& error) {
  std::vector<Chord> chords;
  auto parse = [&](const std::string& name) {
    static const struct {
      const char* suffix;
      std::vector<int> tones;
    } kKinds[] = {{"", {0, 4, 7}},
                  {"m", {0, 3, 7}},
                  {"7", {0, 4, 7, 10}},
                  {"m7", {0, 3, 7, 10}},
                  {"maj7", {0, 4, 7, 11}}};
    if (!name.empty() && name[0] >= 'A' && name[0] <= 'G') {
      int root = kSteps[name[0] - 'A'];
      std::size_t next = 1;
      if (next < name.size() && (name[next] == '#' || name[next] == 'b')) {
        root += name[next] == '#' ? 1 : 11;
        ++next;
      }
      for (const auto& kind : kKinds) {
        if (name.substr(next) == kind.suffix) {
          chords.push_back({root % 12, kind.tones});
          return true;
        }
      }
    }
    error = "unknown chord \"" + name + "\"";
    return false;
  };
  std::istringstream bars(text);
  std::string bar;
  while (bars >> bar) {
    std::size_t slash = bar.find('/');
    if (!parse(bar.substr(0, slash)) ||
        !parse(slash == std::string::npos ? bar : bar.substr(slash + 1))) {
      return {};
    }
  }
  return chords;
}

Passage ComposePassage(Track track, int index) {
  switch (track) {
    case Track::kMenu:
      return ComposeMenu(index);
    case Track::kRace:
      return ComposeRace(index);
    case Track::kWater:
      return ComposeWater(index);
    case Track::kStones:
      return ComposeStones(index);
    case Track::kIsland:
      break;
  }
  return ComposeIsland(index);
}

int FormLength(Track track) {
  switch (track) {
    case Track::kMenu:
      return static_cast<int>(std::size(kMenuForm));
    case Track::kRace:
      return static_cast<int>(std::size(kRaceForm));
    case Track::kWater:
      return static_cast<int>(std::size(kWaterForm));
    case Track::kStones:
      return static_cast<int>(std::size(kStonesForm));
    case Track::kIsland:
      break;
  }
  return static_cast<int>(std::size(kIslandForm));
}

bool IsInScale(Track track, int pitch) {
  // F major, C major (D dorian has the same notes) and B flat major
  const bool f_major = track == Track::kMenu || track == Track::kIsland;
  const int tonic = f_major ? 5 : track == Track::kWater ? 10 : 0;
  const int degree = ((pitch - tonic) % 12 + 12) % 12;
  const int major[] = {0, 2, 4, 5, 7, 9, 11};
  return std::ranges::find(major, degree) != std::end(major);
}

std::vector<Theme> TrackThemes(Track track) {
  switch (track) {
    case Track::kMenu:
      return {std::begin(kMenuThemes), std::end(kMenuThemes)};
    case Track::kRace:
      return {std::begin(kRaceThemes), std::end(kRaceThemes)};
    case Track::kWater:
      return {std::begin(kWaterThemes), std::end(kWaterThemes)};
    case Track::kStones:
      return {std::begin(kStonesThemes), std::end(kStonesThemes)};
    case Track::kIsland:
      break;
  }
  return {std::begin(kIslandThemes), std::end(kIslandThemes)};
}

}  // namespace bibo::audio
