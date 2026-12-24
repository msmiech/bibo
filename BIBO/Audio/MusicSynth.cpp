#include "MusicSynth.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>

#include "../Util/Math.hpp"

namespace bibo::audio {

using math::kTau;
using math::Smooth;

namespace {
/**
 * White noise for the percussion, the same every time
 */
class Noise {
 public:
  explicit Noise(std::uint32_t seed)
      : state_(seed * 2654435761u + 0x9E3779B9u) {
    if (state_ == 0) {
      state_ = 1;  // it would stay 0
    }
  }
  float Next() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return static_cast<float>(state_ >> 8) * (1.0f / 8388608.0f) - 1.0f;
  }

 private:
  std::uint32_t state_;
};

/**
 * Noise without its low frequencies (cymbals, shakers)
 */
class HighNoise {
 public:
  HighNoise(std::uint32_t seed, float cutoff)
      : noise_(seed), smoothing_(cutoff) {}
  float Next() {
    float x = noise_.Next();
    low_ += (x - low_) * smoothing_;
    return x - low_;
  }

 private:
  Noise noise_;
  float smoothing_;
  float low_ = 0.0f;
};

/**
 * exp(-t / time), one step after the other
 */
class Fade {
 public:
  Fade(float time, float step) : factor_(std::exp(-step / time)) {}
  float Next() {
    float value = value_;
    value_ *= factor_;
    if (value_ < 1e-7f) {
      value_ =
          0.0f;  // calculating with ever smaller (denormal) numbers is slow
    }
    return value;
  }

 private:
  float factor_;
  float value_ = 1.0f;
};

/**
 * One partial of a sound
 */
struct Partial {
  float ratio;  // of the frequency of the note
  float gain;
  float decay;  // fades with exp(-decay * t)
};

/**
 * How a note begins and ends
 */
struct Envelope {
  float attack;   // seconds to the full volume
  float hold;     // seconds until the note is released
  float release;  // fades with exp(-t / release) then
};
const float kNeverReleased = std::numeric_limits<float>::max();

/**
 * Sum of fading partials. Each one is a complex number that turns and shrinks
 * by the same factor from one sample to the next: much faster than a sine and
 * an exponential function per sample.
 */
class Partials {
 public:
  Partials(std::initializer_list<Partial> partials, float frequency,
           const Envelope& envelope, float step)
      : envelope_(envelope), release_(envelope.release, step) {
    std::size_t i = 0;
    for (const Partial& partial : partials) {
      float turn = partial.ratio * frequency * step;  // per sample
      if (turn > 0.45f || i >= kMaxPartials) {
        continue;  // too high for the sample rate
      }
      real_[i] = partial.gain;
      float shrink = std::exp(-partial.decay * step);
      turn_real_[i] = shrink * std::cos(kTau * turn);
      turn_imaginary_[i] = shrink * std::sin(kTau * turn);
      ++i;
    }
  }

  float Next(float t) {
    // Without branches and in groups of four, so that the compiler calculates
    // several partials at once
    std::array<float, 4> sums;
    for (std::size_t i = 0; i < 4; ++i) {
      sums[i] = imaginary_[i] + imaginary_[i + 4];
    }
    float value = (sums[0] + sums[1]) + (sums[2] + sums[3]);
    for (std::size_t i = 0; i < kMaxPartials; ++i) {
      const float real = real_[i], imaginary = imaginary_[i];
      real_[i] = real * turn_real_[i] - imaginary * turn_imaginary_[i];
      imaginary_[i] = real * turn_imaginary_[i] + imaginary * turn_real_[i];
    }
    if (t < envelope_.attack) {
      value *= t / envelope_.attack;
    }
    return t > envelope_.hold ? value * release_.Next() : value;
  }

 private:
  static constexpr std::size_t kMaxPartials = 8;
  std::array<float, kMaxPartials> real_{}, imaginary_{}, turn_real_{},
      turn_imaginary_{};
  Envelope envelope_;
  Fade release_;
};

/**
 * The stereo sound of a section, and what goes into its echo
 */
class Mixer {
 public:
  Mixer(int sample_rate, std::size_t frames)
      : step(1.0f / static_cast<float>(sample_rate)),
        rate_(static_cast<float>(sample_rate)),
        dry_(2 * frames, 0.0f),
        echo_(2 * frames, 0.0f) {}

  /**
   * @param start Seconds
   * @param duration Seconds, the sound begins and ends at zero
   * @param voice Returns the sound at a time after its start, called for every
   * sample
   */
  template <typename Voice>
  void Play(const ScoreNote& note, float start, float duration, Voice voice) {
    const std::size_t total = dry_.size() / 2;
    const std::size_t first =
        static_cast<std::size_t>(std::max(0L, std::lround(start * rate_)));
    if (first >= total) {
      return;
    }
    const std::size_t count =
        std::min(static_cast<std::size_t>(duration * rate_), total - first);
    const std::size_t fade = std::min(
        count,
        std::max<std::size_t>(1, static_cast<std::size_t>(kFadeOut * rate_)));
    const float angle =
        (std::clamp(note.pan, -1.0f, 1.0f) + 1.0f) * 0.25f * math::kPi;
    const float left = std::cos(angle) * note.gain,
                right = std::sin(angle) * note.gain;
    float* dry = &dry_[2 * first];
    float* echo = &echo_[2 * first];
    for (std::size_t i = 0; i < count; ++i) {
      const float t = static_cast<float>(i) * step;
      float value = voice(t);
      if (t < kFadeIn) {
        value *= t / kFadeIn;
      }
      if (count - i <= fade) {
        value *= static_cast<float>(count - i - 1) / static_cast<float>(fade);
      }
      dry[2 * i] += value * left;
      dry[2 * i + 1] += value * right;
      if (note.echo) {
        echo[2 * i] += value * left;
        echo[2 * i + 1] += value * right;
      }
    }
  }

  /**
   * Adds the ping-pong echo and returns the sound
   */
  std::vector<float> Finish(float delay_seconds, float feedback, float wet_gain,
                            float gain) {
    const std::size_t total = dry_.size() / 2;
    const std::size_t delay = std::max<std::size_t>(
        1, static_cast<std::size_t>(delay_seconds * rate_));
    // Every echo is the delayed sound plus the echo before it from the other
    // side
    std::vector<float> wet(2 * total, 0.0f);
    for (std::size_t i = delay; i < total; ++i) {
      const std::size_t before = i - delay;
      wet[2 * i] = 0.5f * (echo_[2 * before] + echo_[2 * before + 1]) +
                   feedback * wet[2 * before + 1];
      wet[2 * i + 1] = feedback * wet[2 * before];
    }
    for (std::size_t i = 0; i < dry_.size(); ++i) {
      dry_[i] = gain * (dry_[i] + wet_gain * wet[i]);
    }
    return std::move(dry_);
  }

  const float step;  // seconds from one sample to the next

 private:
  // The start and the end of every sound, so that it does not click (seconds)
  static constexpr float kFadeIn = 0.0003f, kFadeOut = 0.012f;
  const float rate_;
  std::vector<float> dry_, echo_;
};

/**
 * The phase of a tone, in turns
 */
class Oscillator {
 public:
  /**
   * @param turn Of this sample
   * @return 0 to 1
   */
  float Next(float turn) {
    phase_ += turn;
    if (phase_ >= 1.0f) {
      phase_ -= 1.0f;
    }
    return phase_;
  }

 private:
  float phase_ = 0.0f;
};

/**
 * sin(2 pi phase) for a phase from 0 on: a polynomial, exact to a hundred
 * thousandth and much faster than std::sin
 */
float Sine(float phase) {
  float x = phase - static_cast<float>(static_cast<int>(phase)) - 0.5f;
  // -sin(2 pi x) for x from -1/2 to 1/2, folded to a quarter of a turn
  if (x > 0.25f) {
    x = 0.5f - x;
  } else if (x < -0.25f) {
    x = -0.5f - x;
  }
  const float y = kTau * x, square = y * y;
  return -y *
         (1.0f + square * (-1.0f / 6.0f +
                           square * (1.0f / 120.0f +
                                     square * (-1.0f / 5040.0f +
                                               square * (1.0f / 362880.0f)))));
}

/**
 * Whistle and flute: a tone with breath and a vibrato that sets in on long
 * notes
 */
struct Wind {
  float attack, release;
  float vibrato, vibrato_rate;
  float second, third;  // harmonics
  float breath;
};

/**
 * Synthesizes one note
 * @param length Seconds the note is held
 * @param seed For the noise
 */
void PlayNote(Mixer& mixer, const ScoreNote& note, float start, float length,
              std::uint32_t seed) {
  const float step = mixer.step;
  const float frequency = NoteFrequency(note.pitch);
  auto play_partials = [&](std::initializer_list<Partial> partials,
                           const Envelope& envelope, float duration) {
    mixer.Play(note, start, duration,
               [voice = Partials(partials, frequency, envelope, step)](
                   float t) mutable { return voice.Next(t); });
  };
  auto play_wind = [&](const Wind& wind) {
    mixer.Play(
        note, start, length + 7.0f * wind.release,
        [=, oscillator = Oscillator(), noise = Noise(seed),
         release = Fade(wind.release, step)](float t) mutable {
          float vibrato = 1.0f + wind.vibrato * Sine(wind.vibrato_rate * t) *
                                     Smooth((t - 0.15f) / 0.3f);
          float phase = oscillator.Next(frequency * vibrato * step);
          float envelope = Smooth(t / wind.attack);
          if (t > length) {
            envelope *= release.Next();
          }
          return envelope *
                 (Sine(phase) + wind.second * Sine(2.0f * phase) +
                  wind.third * Sine(3.0f * phase) + wind.breath * noise.Next());
        });
  };

  switch (note.instrument) {
    case Instrument::kSteelDrum:
      // Bright partials that die away quickly, the octave is strong
      play_partials({{1.0f, 1.0f, 2.0f},
                     {2.0f, 0.5f, 3.2f},
                     {3.01f, 0.2f, 5.0f},
                     {4.18f, 0.08f, 9.0f},
                     {6.1f, 0.05f, 16.0f}},
                    {0.004f, 0.85f * length, 0.09f}, 0.85f * length + 0.6f);
      break;
    case Instrument::kWhistle:
      play_wind({0.045f, 0.06f, 0.007f, 5.6f, 0.12f, 0.0f, 0.02f});
      break;
    case Instrument::kFlute:
      // Softer, with more harmonics and breath
      play_wind({0.07f, 0.1f, 0.004f, 4.8f, 0.3f, 0.12f, 0.035f});
      break;
    case Instrument::kMarimba:
      // A soft wooden tone, the overtones of the bar fade first
      play_partials(
          {{1.0f, 1.0f, 5.0f}, {3.93f, 0.35f, 14.0f}, {9.87f, 0.12f, 35.0f}},
          {0.0015f, kNeverReleased, 1.0f}, 1.1f);
      break;
    case Instrument::kKalimba:
      play_partials({{1.0f, 1.0f, 3.2f},
                     {2.0f, 0.14f, 4.5f},
                     {5.42f, 0.2f, 16.0f},
                     {8.9f, 0.07f, 30.0f}},
                    {0.002f, kNeverReleased, 1.0f}, 1.6f);
      break;
    case Instrument::kUkulele:
      // A string plucked at a quarter of its length: no fourth harmonic
      play_partials({{1.0f, 0.7f, 3.5f},
                     {2.0f, 0.5f, 5.0f},
                     {3.0f, 0.24f, 7.0f},
                     {5.01f, 0.14f, 11.0f},
                     {6.02f, 0.12f, 14.0f},
                     {7.03f, 0.07f, 18.0f}},
                    {0.002f, length, 0.05f}, std::min(length + 0.35f, 1.5f));
      break;
    case Instrument::kGlockenspiel:
      play_partials(
          {{1.0f, 1.0f, 2.8f}, {2.76f, 0.3f, 6.0f}, {5.4f, 0.12f, 14.0f}},
          {0.001f, kNeverReleased, 1.0f}, 2.0f);
      break;
    case Instrument::kBrass:
      play_partials({{1.0f, 0.8f, 0.6f},
                     {2.0f, 0.6f, 0.8f},
                     {3.0f, 0.42f, 1.2f},
                     {4.0f, 0.26f, 1.8f},
                     {5.0f, 0.15f, 2.6f},
                     {6.0f, 0.08f, 3.6f}},
                    {0.03f, 0.8f * length, 0.05f}, 0.8f * length + 0.35f);
      break;
    case Instrument::kPad:
      play_partials({{1.0f, 1.0f, 0.0f},
                     {2.0f, 0.35f, 0.0f},
                     {3.0f, 0.16f, 0.0f},
                     {4.0f, 0.06f, 0.0f}},
                    {0.6f, length, 0.35f}, length + 2.2f);
      break;
    case Instrument::kBass:
      play_partials(
          {{1.0f, 1.0f, 1.8f}, {2.0f, 0.5f, 5.5f}, {3.0f, 0.24f, 9.0f}},
          {0.004f, length, 0.05f}, length + 0.35f);
      break;
    case Instrument::kKick:
      mixer.Play(note, start, 0.8f,
                 [=, oscillator = Oscillator(), noise = Noise(7u),
                  drop = Fade(0.035f, step), body = Fade(0.14f, step),
                  click = Fade(0.002f, step)](float t) mutable {
                   float phase =
                       oscillator.Next((48.0f + 120.0f * drop.Next()) * step);
                   return Sine(phase) * body.Next() *
                              std::min(1.0f, t / 0.001f) +
                          0.3f * click.Next() * noise.Next();
                 });
      break;
    case Instrument::kRim:
      // A short tone and a crack of noise
      mixer.Play(
          note, start, 0.45f,
          [=, oscillator = Oscillator(), noise = HighNoise(seed, 0.3f),
           tone = Fade(0.05f, step), crack = Fade(0.07f, step)](float) mutable {
            return 0.6f * Sine(oscillator.Next(185.0f * step)) * tone.Next() +
                   noise.Next() * crack.Next();
          });
      break;
    case Instrument::kDrum:
      // A skin drum hit by hand
      play_partials({{1.0f, 1.0f, 9.0f},
                     {1.59f, 0.4f, 16.0f},
                     {2.14f, 0.25f, 24.0f},
                     {2.65f, 0.15f, 32.0f},
                     {4.2f, 0.12f, 60.0f}},
                    {0.0015f, kNeverReleased, 1.0f}, 0.7f);
      break;
    case Instrument::kWoodBlock:
      play_partials({{1.0f, 1.0f, 33.0f}, {1.47f, 0.4f, 50.0f}},
                    {0.0005f, kNeverReleased, 1.0f}, 0.2f);
      break;
    case Instrument::kHiHat:
    case Instrument::kOpenHiHat: {
      const float time = note.instrument == Instrument::kHiHat ? 0.02f : 0.06f;
      mixer.Play(note, start, 6.0f * time,
                 [noise = HighNoise(seed, 0.6f), fade = Fade(time, step)](
                     float) mutable { return noise.Next() * fade.Next(); });
      break;
    }
    case Instrument::kShaker:
      mixer.Play(note, start, 0.18f,
                 [noise = HighNoise(seed, 0.45f),
                  fade = Fade(0.03f, step)](float t) mutable {
                   return noise.Next() * std::min(1.0f, t / 0.012f) *
                          fade.Next();
                 });
      break;
    case Instrument::kSplash:
      mixer.Play(note, start, 2.2f,
                 [noise = HighNoise(seed, 0.5f),
                  fade = Fade(0.45f, step)](float t) mutable {
                   return noise.Next() * std::min(1.0f, t / 0.002f) *
                          fade.Next();
                 });
      break;
    case Instrument::kSlideWhistle: {
      const float interval = note.glide_to - note.pitch;
      mixer.Play(
          note, start, length, [=, oscillator = Oscillator()](float t) mutable {
            float glide = std::exp2(interval / 12.0f * Smooth(t / length)) *
                          (1.0f + 0.01f * Sine(6.0f * t));
            float phase = oscillator.Next(frequency * glide * step);
            float envelope = std::min(1.0f, t / 0.03f) *
                             std::min(1.0f, std::max(0.0f, length - t) / 0.08f);
            return envelope * (Sine(phase) + 0.1f * Sine(2.0f * phase));
          });
      break;
    }
    case Instrument::kSpring:
      // Boing
      mixer.Play(
          note, start, 2.0f,
          [=, oscillator = Oscillator(), wobble = Fade(0.285f, step),
           fade = Fade(0.33f, step)](float t) mutable {
            float phase = oscillator.Next(
                frequency *
                (1.0f + 0.45f * Sine(7.0f * t) * wobble.Next() - 0.08f * t) *
                step);
            return fade.Next() * std::min(1.0f, t / 0.003f) *
                   (Sine(phase) + 0.3f * Sine(3.0f * phase));
          });
      break;
    case Instrument::kWaves:
      // Surf or wind: soft noise that swells and gets brighter, then ebbs away
      mixer.Play(
          note, start, length,
          [=, noise = Noise(seed), low = 0.0f, lower = 0.0f](float t) mutable {
            float swell = std::sin(0.5f * kTau * t / length);
            swell *= swell;
            float smoothing =
                1.0f - std::exp(-kTau * (250.0f + 900.0f * swell) * step);
            low += (noise.Next() - low) * smoothing;
            lower += (low - lower) * smoothing;
            return swell * lower;
          });
      break;
  }
}

/**
 * Seconds of silence after which an echo is not heard any more (a thousandth)
 */
float EchoTime(const Passage& passage, float beat) {
  float echoes = std::ceil(std::log(0.001f) / std::log(passage.echo_feedback));
  return passage.echo_beats * beat * (echoes + 1.0f);
}
}  // namespace

Section RenderSection(Track track, int index, int sample_rate) {
  Section section;
  section.track = track;
  section.index = index;
  section.sample_rate = sample_rate;
  const Passage passage = ComposePassage(track, index / kSectionsPerPassage);
  if (sample_rate <= 0 || passage.beats_per_minute <= 0.0f) {
    return section;
  }
  const float rate = static_cast<float>(sample_rate);
  const float beat = 60.0f / passage.beats_per_minute;
  const float beats = static_cast<float>(kSectionBars * kBeatsPerBar);
  const float first_beat =
      static_cast<float>(index % kSectionsPerPassage) * beats;
  section.frames = static_cast<std::size_t>(std::lround(beats * beat * rate));

  // The longest notes sound 2.5 seconds after their end. The tail must be over
  // when the next section ends.
  const float tail = 2.5f + EchoTime(passage, beat);
  const std::size_t total =
      section.frames +
      std::min(static_cast<std::size_t>(tail * rate), section.frames);
  Mixer mixer(sample_rate, total);
  std::uint32_t seed = static_cast<std::uint32_t>(index) * 1000u + 1u;
  for (const ScoreNote& note : passage.notes) {
    ++seed;
    if (note.start >= first_beat && note.start < first_beat + beats) {
      PlayNote(mixer, note, (note.start - first_beat) * beat + note.delay,
               note.length * beat, seed);
    }
  }
  section.samples =
      mixer.Finish(passage.echo_beats * beat, passage.echo_feedback,
                   passage.echo_gain, passage.gain);

  // Whatever is left of the tail fades out, and the silence after it is not
  // kept
  const std::size_t fade =
      std::min(total - section.frames, static_cast<std::size_t>(0.5f * rate));
  for (std::size_t i = 0; i < fade; ++i) {
    const float gain = static_cast<float>(i) / static_cast<float>(fade);
    section.samples[2 * (total - 1 - i)] *= gain;
    section.samples[2 * (total - 1 - i) + 1] *= gain;
  }
  std::size_t end = total;
  while (end > section.frames &&
         std::abs(section.samples[2 * end - 2]) < 1e-5f &&
         std::abs(section.samples[2 * end - 1]) < 1e-5f) {
    --end;
  }
  section.samples.resize(2 * end);
  section.samples.shrink_to_fit();
  return section;
}

}  // namespace bibo::audio
