#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include "Audio/Music.hpp"
#include "Audio/MusicSynth.hpp"

using bibo::audio::ComposePassage;
using bibo::audio::FormLength;
using bibo::audio::Instrument;
using bibo::audio::IsInScale;
using bibo::audio::IsMelodic;
using bibo::audio::kPassageBars;
using bibo::audio::kPassageBeats;
using bibo::audio::kSectionsPerPassage;
using bibo::audio::kTrackCount;
using bibo::audio::Note;
using bibo::audio::ParseChords;
using bibo::audio::ParseMelody;
using bibo::audio::Passage;
using bibo::audio::RenderSection;
using bibo::audio::ScoreNote;
using bibo::audio::Section;
using bibo::audio::Theme;
using bibo::audio::Track;
using bibo::audio::TrackName;
using bibo::audio::TrackThemes;

namespace {
std::vector<Track> AllTracks() {
  std::vector<Track> tracks;
  for (int i = 0; i < kTrackCount; ++i) {
    tracks.push_back(static_cast<Track>(i));
  }
  return tracks;
}

/**
 * Who plays what and when, without the small differences of every note
 */
using Arrangement = std::set<std::tuple<Instrument, float, long>>;
Arrangement ArrangementOf(const Passage& passage) {
  Arrangement arrangement;
  for (const ScoreNote& note : passage.notes) {
    arrangement.insert({note.instrument, note.start, std::lround(note.pitch)});
  }
  return arrangement;
}

/**
 * The sections of a track one after the other, as MusicMix plays them
 */
std::vector<float> Join(Track track, int sections, int sample_rate) {
  std::vector<float> samples;
  std::size_t start = 0;
  for (int index = 0; index < sections; ++index) {
    Section section = RenderSection(track, index, sample_rate);
    samples.resize(std::max(samples.size(), start + section.samples.size()));
    for (std::size_t i = 0; i < section.samples.size(); ++i) {
      samples[start + i] += section.samples[i];
    }
    start += 2 * section.frames;
  }
  samples.resize(start);
  return samples;
}
}  // namespace

TEST_CASE("The themes of the music are 8 bars each", "[audio]") {
  for (Track track : AllTracks()) {
    for (const Theme& theme : TrackThemes(track)) {
      std::string error;
      CAPTURE(TrackName(track), theme.name);
      CHECK(ParseChords(theme.chords, error).size() == 2 * kPassageBars);
      CHECK(error.empty());
      for (const std::string text : {theme.melody, theme.answer}) {
        if (text.empty()) {
          continue;
        }
        std::vector<Note> notes = ParseMelody(text, 0.0f, error);
        CAPTURE(text, error);
        REQUIRE_FALSE(notes.empty());
        CHECK(std::count(text.begin(), text.end(), '|') == kPassageBars - 1);
        const Note& last = notes.back();
        CHECK(last.start + last.length <=
              (theme.open_end ? kPassageBeats - 2 : kPassageBeats));
      }
    }
  }
}

TEST_CASE("The notes of the music fit together", "[audio]") {
  for (Track track : AllTracks()) {
    int strong = 0, strong_in_chord = 0;
    for (int index = 0; index < 3 * FormLength(track); ++index) {
      Passage passage = ComposePassage(track, index);
      REQUIRE(passage.chords.size() == 2 * kPassageBars);
      for (const ScoreNote& note : passage.notes) {
        const int pitch = static_cast<int>(std::lround(note.pitch));
        CAPTURE(TrackName(track), index, static_cast<int>(note.instrument),
                note.start, pitch);
        REQUIRE(note.start >= 0.0f);
        REQUIRE(note.start < static_cast<float>(kPassageBeats));
        REQUIRE(note.gain > 0.0f);
        REQUIRE(std::abs(note.pan) <= 1.0f);
        if (!IsMelodic(note.instrument)) {
          continue;
        }
        const bool in_chord = passage.ChordAt(note.start).Contains(pitch);
        if (!note.lead) {
          REQUIRE(in_chord);  // the accompaniment
          continue;
        }
        REQUIRE((in_chord || IsInScale(track, pitch)));
        // The melody may pass through other notes, but not rest on them
        if (std::fmod(note.start, 2.0f) == 0.0f && note.length >= 1.0f) {
          ++strong;
          strong_in_chord += in_chord ? 1 : 0;
          CHECK(in_chord);
        }
      }
    }
    CAPTURE(TrackName(track), strong, strong_in_chord);
    CHECK(strong > 0);
  }
}

TEST_CASE("Exploring for a long time does not repeat the same music",
          "[audio]") {
  for (Track track : AllTracks()) {
    const int form = FormLength(track);
    std::map<Arrangement, int> played;
    for (int index = 0; index < 8 * form; ++index) {
      auto [other, is_new] =
          played.insert({ArrangementOf(ComposePassage(track, index)), index});
      CAPTURE(TrackName(track), index, other->second);
      CHECK(is_new);
    }
  }
  // Three minutes until the themes of the island come again
  const Passage island = ComposePassage(Track::kIsland, 0);
  const float seconds =
      static_cast<float>(FormLength(Track::kIsland) * kPassageBeats) * 60.0f /
      island.beats_per_minute;
  CHECK(seconds > 180.0f);
}

TEST_CASE("The tracks differ in their tempo", "[audio]") {
  auto tempo = [](Track track) {
    return ComposePassage(track, 0).beats_per_minute;
  };
  CHECK(tempo(Track::kRace) > tempo(Track::kIsland));
  CHECK(tempo(Track::kIsland) > tempo(Track::kMenu));
  CHECK(tempo(Track::kMenu) > tempo(Track::kWater));
}

TEST_CASE("The tracks are loud, but not too loud", "[audio]") {
  const int sample_rate = 11025;  // enough for the test, the game uses 44100
  for (Track track : AllTracks()) {
    std::vector<float> samples =
        Join(track, kSectionsPerPassage * FormLength(track), sample_rate);
    float peak = 0.0f, sum = 0.0f;
    std::size_t not_finite = 0;
    for (float sample : samples) {
      not_finite += std::isfinite(sample) ? 0 : 1;
      peak = std::max(peak, std::abs(sample));
      sum += sample * sample;
    }
    const float rms = std::sqrt(sum / static_cast<float>(samples.size()));
    CAPTURE(TrackName(track), peak, rms);
    CHECK(not_finite == 0);
    CHECK(peak < 0.98f);
    CHECK(rms > 0.05f);  // music, not silence
    CHECK(rms < 0.25f);
  }
}

TEST_CASE("The sections of the music meet without a gap or a click",
          "[audio]") {
  const int sample_rate = 11025;
  const std::size_t window = 2 * 550;  // 50 ms
  auto rms = [](const std::vector<float>& samples, std::size_t first,
                std::size_t count) {
    float sum = 0.0f;
    for (std::size_t i = first; i < first + count; ++i) {
      sum += samples[i] * samples[i];
    }
    return std::sqrt(sum / static_cast<float>(count));
  };
  for (Track track : AllTracks()) {
    for (int index = 0; index < kSectionsPerPassage * FormLength(track);
         ++index) {
      Section section = RenderSection(track, index, sample_rate);
      const std::size_t end = 2 * section.frames;
      CAPTURE(TrackName(track), index);
      // It is added to the tail of the section before it, from silence on
      CHECK(std::abs(section.samples[0]) < 1e-3f);
      CHECK(std::abs(section.samples[1]) < 1e-3f);
      // The notes and the echoes go on after the end ...
      REQUIRE(section.samples.size() > end + window);
      CHECK(rms(section.samples, end, window) >
            0.1f * rms(section.samples, end - window, window));
      // ... until they have faded away, before the next section ends
      CHECK(section.samples.size() <= 2 * end);
      CHECK(rms(section.samples, section.samples.size() - window, window) <
            1e-3f);
    }
  }
}

TEST_CASE("The sections of the music are the same every time", "[audio]") {
  const int sample_rate = 8000;
  for (Track track : AllTracks()) {
    CAPTURE(TrackName(track));
    Section section = RenderSection(track, 3, sample_rate);
    CHECK(section.track == track);
    CHECK(section.index == 3);
    CHECK(section.samples == RenderSection(track, 3, sample_rate).samples);
    CHECK(section.samples != RenderSection(track, 1, sample_rate).samples);
  }
}

// Not part of the tests (hidden): BIBO_MUSIC_DIR=<folder> bibo_tests "[listen]"
TEST_CASE("Writes the tracks to sound files to listen to them", "[.][listen]") {
  const char* folder = std::getenv("BIBO_MUSIC_DIR");
  REQUIRE(folder != nullptr);
  std::vector<int> written(kTrackCount, 0);
  std::vector<std::thread> writers;
  for (Track track : AllTracks()) {
    writers.emplace_back([track, folder, &written] {
      const int sample_rate = 44100;
      // Every theme twice, to hear how the arrangements differ
      std::vector<float> samples =
          Join(track, 2 * kSectionsPerPassage * FormLength(track), sample_rate);
      std::ofstream file(std::string(folder) + "/" + TrackName(track) + ".wav",
                         std::ios::binary);
      std::string data;
      auto write = [&data](std::uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) {
          data += static_cast<char>((value >> (8 * i)) & 0xFFu);
        }
      };
      const std::uint32_t size = static_cast<std::uint32_t>(2 * samples.size());
      data += "RIFF";
      write(36 + size, 4);
      data += "WAVEfmt ";
      write(16, 4);
      write(1, 2);  // PCM, stereo, 16 bits
      write(2, 2);
      write(sample_rate, 4);
      write(4 * sample_rate, 4);
      write(4, 2);
      write(16, 2);
      data += "data";
      write(size, 4);
      for (float sample : samples) {
        write(static_cast<std::uint32_t>(static_cast<std::int32_t>(
                  std::lround(std::clamp(sample, -1.0f, 1.0f) * 32767.0f))),
              2);
      }
      file.write(data.data(), static_cast<std::streamsize>(data.size()));
      file.flush();
      written[static_cast<std::size_t>(track)] = file.good() ? 1 : 0;
    });
  }
  for (std::thread& writer : writers) {
    writer.join();
  }
  CHECK(std::ranges::count(written, 1) == kTrackCount);
}
