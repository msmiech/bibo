#include <algorithm>
#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cmath>
#include <numbers>
#include <thread>
#include <vector>

#include "Audio/MusicMix.hpp"
#include "Audio/MusicSynth.hpp"

using bibo::audio::kSectionsPerPassage;
using bibo::audio::MusicMix;
using bibo::audio::RenderSection;
using bibo::audio::Section;
using bibo::audio::Track;

namespace {
const int kRate = 8000;
const std::size_t kBlock = 160;  // 20 ms, like a call of the audio device

/**
 * Plays the music, the composer is always in time
 */
std::vector<float> Play(MusicMix& mix, float seconds, bool compose = true) {
  std::vector<float> samples;
  std::vector<float> block(2 * kBlock);
  const int blocks = static_cast<int>(
      std::lround(seconds * static_cast<float>(kRate) / kBlock));
  for (int i = 0; i < blocks; ++i) {
    while (compose && mix.ComposeNext()) {
    }
    mix.Mix(block.data(), kBlock);
    samples.insert(samples.end(), block.begin(), block.end());
  }
  return samples;
}

float Peak(const std::vector<float>& samples) {
  float peak = 0.0f;
  for (float sample : samples) {
    peak = std::max(peak, std::abs(sample));
  }
  return peak;
}

float Rms(const std::vector<float>& samples) {
  float sum = 0.0f;
  for (float sample : samples) {
    sum += sample * sample;
  }
  return std::sqrt(sum / static_cast<float>(samples.size()));
}

/**
 * The largest difference between the samples and what a section sounds like
 * @param offset Of the section in the samples (frames)
 */
float DifferenceTo(const std::vector<float>& samples, std::size_t offset,
                   const Section& section, std::size_t first,
                   std::size_t count) {
  float difference = 0.0f;
  for (std::size_t i = 2 * first; i < 2 * (first + count); ++i) {
    difference =
        std::max(difference, std::abs(samples[2 * offset + i] -
                                      MusicMix::kVolume * section.samples[i]));
  }
  return difference;
}
}  // namespace

TEST_CASE("The sections of a track are played one after the other", "[audio]") {
  MusicMix mix(kRate);
  mix.SetTrack(Track::kRace);
  Section first = RenderSection(Track::kRace, 0, kRate);
  Section second = RenderSection(Track::kRace, 1, kRate);
  std::vector<float> samples = Play(mix, 11.0f);
  REQUIRE(samples.size() / 2 > first.frames + second.frames / 2);

  // Fades in
  CHECK(std::abs(samples[0]) < 1e-3f);
  const std::size_t faded_in =
      static_cast<std::size_t>(1.1f * MusicMix::kFadeTime * kRate);
  CHECK(DifferenceTo(samples, 0, first, faded_in, first.frames - faded_in) <
        1e-5f);
  // The end of the first section still sounds in the second one
  const std::size_t tail = first.TotalFrames() - first.frames;
  REQUIRE(tail > 0);
  for (std::size_t i = 0; i < tail; ++i) {
    first.samples[2 * i] =
        first.samples[2 * (first.frames + i)] + second.samples[2 * i];
    first.samples[2 * i + 1] =
        first.samples[2 * (first.frames + i) + 1] + second.samples[2 * i + 1];
  }
  const std::size_t rest = samples.size() / 2 - first.frames;
  CHECK(DifferenceTo(samples, first.frames, first, 0, std::min(tail, rest)) <
        1e-5f);
  if (rest > tail) {
    CHECK(DifferenceTo(samples, first.frames, second, tail, rest - tail) <
          1e-5f);
  }
}

TEST_CASE("A track fades into another one, both equally loud together",
          "[audio]") {
  MusicMix mix(kRate);
  mix.SetTrack(Track::kIsland);
  const std::size_t played = Play(mix, 1.0f).size();
  mix.SetTrack(Track::kRace);
  std::vector<float> samples = Play(mix, 2.0f);
  const Section island = RenderSection(Track::kIsland, 0, kRate);
  const Section race = RenderSection(Track::kRace, 0, kRate);
  float difference = 0.0f;
  for (std::size_t i = 0; i < samples.size(); ++i) {
    const float progress =
        std::min(1.0f, static_cast<float>(i / 2) /
                           (MusicMix::CrossfadeTime(Track::kRace) * kRate));
    const float expected =
        std::cos(0.5f * std::numbers::pi_v<float> * progress) *
            island.samples[played + i] +
        std::sin(0.5f * std::numbers::pi_v<float> * progress) * race.samples[i];
    difference = std::max(difference,
                          std::abs(samples[i] - MusicMix::kVolume * expected));
  }
  CHECK(difference < 1e-3f);
}

TEST_CASE("The music is never silent when the track changes", "[audio]") {
  MusicMix mix(kRate);
  mix.SetTrack(Track::kIsland);
  Play(mix, 4.0f);
  for (Track next : {Track::kWater, Track::kStones, Track::kIsland,
                     Track::kRace, Track::kMenu}) {
    CAPTURE(TrackName(next));
    mix.SetTrack(next);
    std::vector<float> samples =
        Play(mix, 1.0f + MusicMix::CrossfadeTime(next));
    const std::ptrdiff_t half_second = kRate;  // stereo
    for (auto part = samples.begin(); samples.end() - part >= half_second;
         part += half_second) {
      CHECK(Rms({part, part + half_second}) > 0.01f);
    }
    CHECK(Peak(samples) < 0.75f);
    Play(mix, 2.0f);
  }
}

TEST_CASE("A track goes on with another passage when the bear comes back",
          "[audio]") {
  MusicMix mix(kRate);
  mix.SetTrack(Track::kIsland);
  Play(mix, 4.0f);
  mix.SetTrack(Track::kRace);
  Play(mix, 4.0f);
  mix.SetTrack(Track::kIsland);
  std::vector<float> samples = Play(mix, 5.0f);
  // The second passage, not the first one again
  const std::size_t faded_in = static_cast<std::size_t>(
      MusicMix::CrossfadeTime(Track::kIsland) * kRate + 1);
  const std::size_t count = samples.size() / 2 - faded_in;
  CHECK(DifferenceTo(samples, 0,
                     RenderSection(Track::kIsland, kSectionsPerPassage, kRate),
                     faded_in, count) < 1e-5f);
  CHECK(DifferenceTo(samples, 0, RenderSection(Track::kIsland, 0, kRate),
                     faded_in, count) > 0.01f);
}

TEST_CASE("Changing the track back and forth ends with the right one",
          "[audio]") {
  MusicMix mix(kRate);
  for (int i = 0; i < 20; ++i) {
    mix.SetTrack(i % 2 == 0 ? Track::kIsland : Track::kRace);
    Play(mix, 0.1f * static_cast<float>(i % 4));
  }
  mix.SetTrack(Track::kStones);
  Play(mix, 12.0f);  // the crossfades end one after the other
  mix.SetTrack(Track::kWater);
  std::vector<float> samples = Play(mix, 5.0f);
  const std::size_t faded_in = static_cast<std::size_t>(
      MusicMix::CrossfadeTime(Track::kWater) * kRate + 1);
  CHECK(DifferenceTo(samples, 0, RenderSection(Track::kWater, 0, kRate),
                     faded_in, samples.size() / 2 - faded_in) < 1e-5f);
}

TEST_CASE("The music can be switched off and on", "[audio]") {
  SECTION("From the start: nothing is synthesized and nothing is heard") {
    MusicMix mix(kRate, false);
    mix.SetTrack(Track::kIsland);
    CHECK_FALSE(mix.ComposeNext());
    CHECK(Peak(Play(mix, 1.0f)) == 0.0f);
    mix.SetEnabled(true);
    CHECK(Peak(Play(mix, 2.0f)) > 0.05f);
  }
  SECTION("It goes on where it was") {
    MusicMix mix(kRate);
    mix.SetTrack(Track::kIsland);
    Play(mix, 1.0f);
    mix.SetEnabled(false);
    std::vector<float> fade = Play(mix, 0.4f);
    CHECK(std::abs(fade.back()) < 1e-6f);
    CHECK(Peak(Play(mix, 10.0f)) == 0.0f);
    mix.SetEnabled(true);
    std::vector<float> samples = Play(mix, 1.0f);
    // 1 s was played, and the blocks in which it faded out
    const std::size_t position =
        static_cast<std::size_t>(kRate) +
        kBlock * static_cast<std::size_t>(
                     std::ceil(MusicMix::kFadeTime * kRate / kBlock));
    Section section = RenderSection(Track::kIsland, 0, kRate);
    section.samples.erase(
        section.samples.begin(),
        section.samples.begin() + static_cast<std::ptrdiff_t>(2 * position));
    const std::size_t faded_in =
        static_cast<std::size_t>(1.1f * MusicMix::kFadeTime * kRate);
    CHECK(DifferenceTo(samples, 0, section, faded_in,
                       samples.size() / 2 - faded_in) < 1e-5f);
  }
  SECTION("It begins with the track that suits the game by then") {
    MusicMix mix(kRate);
    mix.SetTrack(Track::kIsland);
    Play(mix, 1.0f);
    mix.SetEnabled(false);
    Play(mix, 1.0f);
    mix.SetTrack(Track::kWater);
    mix.SetEnabled(true);
    std::vector<float> samples = Play(mix, 2.0f);
    const std::size_t faded_in =
        static_cast<std::size_t>(1.1f * MusicMix::kFadeTime * kRate);
    CHECK(DifferenceTo(samples, 0, RenderSection(Track::kWater, 0, kRate),
                       faded_in, samples.size() / 2 - faded_in) < 1e-5f);
  }
}

TEST_CASE("The level of the music changes smoothly", "[audio]") {
  MusicMix mix(kRate);
  mix.SetTrack(Track::kIsland);
  Play(mix, 1.0f);
  mix.SetLevel(0.5f);
  Play(mix, 0.4f);
  std::vector<float> quiet = Play(mix, 1.0f);
  Section section = RenderSection(Track::kIsland, 0, kRate);
  const std::size_t position = static_cast<std::size_t>(1.4f * kRate);
  float difference = 0.0f;
  for (std::size_t i = 0; i < quiet.size(); ++i) {
    difference = std::max(
        difference, std::abs(quiet[i] - 0.5f * MusicMix::kVolume *
                                            section.samples[2 * position + i]));
  }
  CHECK(difference < 1e-5f);
}

TEST_CASE("The music waits for a composer that is late", "[audio]") {
  MusicMix mix(kRate);
  mix.SetTrack(Track::kRace);
  CHECK(Peak(Play(mix, 0.5f, false)) == 0.0f);
  REQUIRE(mix.ComposeNext());
  Play(mix, 12.0f, false);  // the notes at the end of the section fade away
  CHECK(Peak(Play(mix, 1.0f, false)) == 0.0f);
  std::vector<float> samples = Play(mix, 1.0f);
  CHECK(DifferenceTo(samples, 0, RenderSection(Track::kRace, 1, kRate), 0,
                     samples.size() / 2) < 1e-5f);
}

TEST_CASE("The composer works beside the audio thread until it is stopped",
          "[audio]") {
  MusicMix mix(kRate);
  std::thread composer([&mix] { mix.RunComposer(); });
  std::atomic<bool> done{false};
  std::atomic<bool> heard{false};
  std::thread audio([&] {
    std::vector<float> block(2 * kBlock);
    while (!done) {
      mix.Mix(block.data(), kBlock);
      if (Peak(block) > 0.01f) {
        heard = true;
      }
      std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
  });
  const Track tracks[] = {Track::kIsland, Track::kRace, Track::kWater};
  for (int i = 0; i < 30; ++i) {
    mix.SetTrack(tracks[i % 3]);
    mix.SetEnabled(i % 5 != 4);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  mix.SetEnabled(true);
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(20);
  while (!heard && std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  mix.Stop();
  composer.join();  // also while it waits for work
  done = true;
  audio.join();
  CHECK(heard);
}
