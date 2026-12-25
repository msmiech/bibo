#ifndef BIBO_AUDIO_SOUNDEFFECTS_HPP_
#define BIBO_AUDIO_SOUNDEFFECTS_HPP_
#include <random>
#include <vector>

namespace bibo {
namespace audio {
/**
 * The sounds of the game besides the music
 */
enum class SoundEffect {
  // a short squeaky, nasal chatter of the beaver while it talks (several
  // variants)
  kBeaver,
  // a low, warm grumble of the bear at the pool while it talks (several
  // variants)
  kBear,
  // a high chitter and trill of a raccoon while it talks or cheers (several
  // variants)
  kRaccoon,
  kCountdown,   // beep of 3, 2, 1
  kGo,          // the higher, longer beep at the start
  kCheckpoint,  // a bright ding
  kSuccess,     // a cheerful jingle when a quest is completed
  kFailure,     // a sad "wah wah" when it failed
  kSplash,      // the bear falls into the water
  // What the bear does (several variants of the ones that repeat)
  kStep,     // a soft pat of a paw
  kJump,     // a springy "hop"
  kLanding,  // a thud
  kStroke,   // paddling in the water
  kBonk,     // it was knocked over
  // What it finds
  kHoney,   // a pluck, the variants go up the scale
  kPerk,    // it got stronger
  kLetter,  // a cork pops, paper rustles
  kLocked,  // a rattle
  kChest,   // the hinge creaks, gold rings
  // What it comes across
  kStarFalls,
  kStarLands,
  kStarFound,
  kFireflies,
  kWhale,    // a long deep call
  kDolphin,  // whistles and clicks (several variants)
  kAchievement,
  kCount
};
constexpr int kSoundEffectCount = static_cast<int>(SoundEffect::kCount);

/**
 * @return How many different versions of the sound there are (e.g. the beaver
 * does not always make the same sound)
 */
int SoundEffectVariants(SoundEffect effect);

/**
 * Chooses the versions of a sound that is played again and again (the voice of
 * an animal) at random: all of them, never the same one twice in a row
 */
class VariantPicker {
 public:
  explicit VariantPicker(SoundEffect effect)
      : variants_(SoundEffectVariants(effect)) {}
  /**
   * @return 0 to SoundEffectVariants - 1
   */
  int Next();

 private:
  int variants_;
  int last_ = 0;
  std::minstd_rand random_;  // the same sounds in every game
};

/**
 * Synthesizes a sound (no sound files), the same every time
 * @param variant 0 to SoundEffectVariants - 1
 * @return Mono samples between -1 and 1
 */
std::vector<float> SynthesizeSoundEffect(SoundEffect effect, int variant,
                                         int sample_rate);
}  // namespace audio
}  // namespace bibo

#endif  // BIBO_AUDIO_SOUNDEFFECTS_HPP_
