#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <string>
#include <vector>

#include "Audio/Music.hpp"
#include "Audio/SoundEffects.hpp"

using bibo::audio::kSoundEffectCount;
using bibo::audio::NoteFrequency;
using bibo::audio::ParseChords;
using bibo::audio::ParseMelody;
using bibo::audio::SoundEffect;
using bibo::audio::VariantPicker;

using bibo::audio::Chord;
using bibo::audio::Note;
using Catch::Matchers::WithinRel;

TEST_CASE("Melodies are read note by note with their bars", "[audio]") {
  std::string error;
  std::vector<Note> notes =
      ParseMelody("A4:.5 C5:.5 F#5:1 r:1 Bb3:1 | E5:4", 8.0f, error);
  CAPTURE(error);
  REQUIRE(notes.size() == 5);
  CHECK(notes[0].pitch == 69);
  CHECK(notes[0].start == 8.0f);
  CHECK(notes[1].pitch == 72);
  CHECK(notes[1].start == 8.5f);
  CHECK(notes[2].pitch == 78);
  CHECK(notes[3].pitch == 58);  // after the rest
  CHECK(notes[3].start == 11.0f);
  CHECK(notes[4].start == 12.0f);
  CHECK(notes[4].length == 4.0f);

  SECTION("A bar must have 4 beats") {
    CHECK(ParseMelody("C5:1 D5:1 E5:1 | F5:4", 0.0f, error).empty());
    CHECK(error.find("bar 1") != std::string::npos);
    CHECK(ParseMelody("C5:4 | F5:2", 0.0f, error).empty());  // the last bar too
  }
  SECTION("Unknown notes") {
    CHECK(ParseMelody("H5:4", 0.0f, error).empty());
    CHECK(ParseMelody("C5 D5:3", 0.0f, error).empty());
    CHECK(ParseMelody("C:4", 0.0f, error).empty());
  }
}

TEST_CASE("Notes have the frequencies of equal temperament", "[audio]") {
  CHECK_THAT(NoteFrequency(69.0f), WithinRel(440.0f, 1e-5f));
  CHECK_THAT(NoteFrequency(81.0f), WithinRel(880.0f, 1e-5f));
  CHECK_THAT(NoteFrequency(60.0f), WithinRel(261.626f, 1e-4f));
}

TEST_CASE("Chords are read bar by bar", "[audio]") {
  std::string error;
  std::vector<Chord> chords = ParseChords("F Bbmaj7 Gm/C7", error);
  CAPTURE(error);
  REQUIRE(chords.size() == 6);  // two per bar
  CHECK(chords[0].root == 5);
  CHECK(chords[0].tones == std::vector<int>{0, 4, 7});
  CHECK(chords[1].root == 5);
  CHECK(chords[2].root == 10);
  CHECK(chords[2].tones == std::vector<int>{0, 4, 7, 11});
  CHECK(chords[4].root == 7);
  CHECK(chords[5].root == 0);
  // C7: C E G B flat, in every octave
  for (int pitch : {48, 64, 79, 58}) {
    CHECK(chords[5].Contains(pitch));
  }
  CHECK_FALSE(chords[5].Contains(65));

  CHECK(ParseChords("F H C7", error).empty());
  CHECK(error.find("\"H\"") != std::string::npos);
  CHECK(ParseChords("F Csus C7", error).empty());
}

TEST_CASE(
    "The sound effects are synthesized: short, not silent, without clipping",
    "[audio]") {
  const int sample_rate = 22050;
  for (int effect = 0; effect < kSoundEffectCount; ++effect) {
    REQUIRE(SoundEffectVariants(static_cast<SoundEffect>(effect)) >= 1);
    for (int variant = 0;
         variant < SoundEffectVariants(static_cast<SoundEffect>(effect));
         ++variant) {
      CAPTURE(effect, variant);
      std::vector<float> samples = SynthesizeSoundEffect(
          static_cast<SoundEffect>(effect), variant, sample_rate);
      REQUIRE_FALSE(samples.empty());
      CHECK(samples.size() < static_cast<std::size_t>(3 * sample_rate));
      float peak = 0.0f;
      for (float sample : samples) {
        REQUIRE(std::isfinite(sample));
        peak = std::max(peak, std::abs(sample));
      }
      CHECK(peak > 0.2f);
      CHECK(peak <= 1.0f);
      // Starts and ends quietly (no click)
      CHECK(std::abs(samples.front()) < 0.05f);
      CHECK(std::abs(samples.back()) < 0.05f);
    }
  }
}

TEST_CASE(
    "The animals use all versions of their voice, never the same one twice in "
    "a "
    "row",
    "[audio]") {
  for (SoundEffect effect :
       {SoundEffect::kBeaver, SoundEffect::kBear, SoundEffect::kRaccoon}) {
    CAPTURE(static_cast<int>(effect));
    const int variants = SoundEffectVariants(effect);
    REQUIRE(variants > 2);
    VariantPicker picker(effect);
    std::vector<int> played(variants, 0);
    int last = -1;
    for (int i = 0; i < 100 * variants; ++i) {
      int variant = picker.Next();
      REQUIRE(variant >= 0);
      REQUIRE(variant < variants);
      REQUIRE(variant != last);
      ++played[variant];
      last = variant;
    }
    // About equally often
    CHECK(*std::ranges::min_element(played) > 50);
    CHECK(*std::ranges::max_element(played) < 200);
  }

  // A sound with one version is always the same
  VariantPicker splash(SoundEffect::kSplash);
  CHECK(splash.Next() == 0);
  CHECK(splash.Next() == 0);
}

TEST_CASE(
    "The beaver makes short sounds that differ from each other, the same every "
    "time",
    "[audio]") {
  const int sample_rate = 22050;
  REQUIRE(SoundEffectVariants(SoundEffect::kBeaver) > 3);
  std::vector<float> first =
      SynthesizeSoundEffect(SoundEffect::kBeaver, 0, sample_rate);
  CHECK(first == SynthesizeSoundEffect(SoundEffect::kBeaver, 0, sample_rate));
  CHECK(first != SynthesizeSoundEffect(SoundEffect::kBeaver, 1, sample_rate));
  // Shorter than the time between two sounds while the beaver talks, so they do
  // not pile up
  for (int variant = 0; variant < SoundEffectVariants(SoundEffect::kBeaver);
       ++variant) {
    CHECK(SynthesizeSoundEffect(SoundEffect::kBeaver, variant, sample_rate)
              .size() < static_cast<std::size_t>(0.21f * sample_rate));
  }
}
