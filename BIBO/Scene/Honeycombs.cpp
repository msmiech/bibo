#include "Honeycombs.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "../Util/Math.hpp"

namespace bibo::scene {

using glm::vec3;

namespace {
// How fast one that the bear is close to flies to it (m/s)
const float kPullSpeed = 13.0f;
}  // namespace

const std::vector<Honeycombs::Perk>& Honeycombs::GetPerks() {
  static const std::vector<Perk> kPerks = {
      {kPerkStep, "Strong paws", "The honey makes you swim faster"},
      {2 * kPerkStep, "Springy legs", "The honey makes you jump higher"},
      {3 * kPerkStep, "Honey rush", "The honey makes you run faster"},
      {kCount, "Golden bear", "All the honey of the island is yours"}};
  return kPerks;
}

const Honeycombs::Perk* Honeycombs::FindPerk(int collected) {
  for (const Perk& perk : GetPerks()) {
    if (perk.needed == collected) {
      return &perk;
    }
  }
  return nullptr;
}

const Honeycombs::Perk* Honeycombs::GetNextPerk() const {
  for (const Perk& perk : GetPerks()) {
    if (perk.needed > collected_) {
      return &perk;
    }
  }
  return nullptr;
}

BearAbilities Honeycombs::GetAbilities() const {
  BearAbilities abilities;
  abilities.swimming = collected_ >= kPerkStep ? 1.4f : 1.0f;
  abilities.jumping = collected_ >= 2 * kPerkStep ? 1.25f : 1.0f;
  abilities.running = collected_ >= 3 * kPerkStep ? 1.15f : 1.0f;
  return abilities;
}

Honeycombs::Honeycombs(const std::vector<vec3>& spots) {
  for (const vec3& spot : spots) {
    combs_.push_back({spot});
  }
}

std::vector<int> Honeycombs::Update(float time_delta, vec3 bear,
                                    bool can_collect) {
  time_ += time_delta;
  since_last_ += time_delta;
  std::vector<int> collected;
  for (std::size_t i = 0; i < combs_.size(); ++i) {
    Comb& comb = combs_[i];
    if (comb.collected) {
      continue;
    }
    const vec3 position = GetPosition(static_cast<int>(i));
    const float away = distance(position, bear);
    if (can_collect && away < kReach) {
      comb.collected = true;
      ++collected_;
      row_ = since_last_ < kRowTime ? row_ + 1 : 0;
      since_last_ = 0.0f;
      collected.push_back(static_cast<int>(i));
    } else if (can_collect && away < kPull) {
      comb.offset +=
          (bear - position) * std::min(kPullSpeed * time_delta / away, 1.0f);
    } else {
      comb.offset *= 1.0f - math::SmoothingFactor(0.3f, time_delta);
    }
  }
  return collected;
}

void Honeycombs::Reset() {
  for (Comb& comb : combs_) {
    comb.offset = vec3(0.0f);
  }
  row_ = 0;
  since_last_ = 1e6f;
}

vec3 Honeycombs::GetPosition(int index) const {
  const Comb& comb = combs_[index];
  const float phase = static_cast<float>(index) * 1.7f;
  return comb.spot + comb.offset +
         math::kUp * (0.15f * std::sin(1.9f * time_ + phase));
}

glm::quat Honeycombs::GetRotation(int index) const {
  return glm::angleAxis(1.4f * time_ + static_cast<float>(index), math::kUp);
}

int Honeycombs::FindClosest(vec3 position,
                            const std::function<bool(vec3)>& accept) const {
  int closest = -1;
  float best = std::numeric_limits<float>::max();
  for (std::size_t i = 0; i < combs_.size(); ++i) {
    const float away = distance(combs_[i].spot, position);
    if (!combs_[i].collected && away < best &&
        (!accept || accept(combs_[i].spot))) {
      best = away;
      closest = static_cast<int>(i);
    }
  }
  return closest;
}

std::string Honeycombs::Save() const {
  std::string text;
  for (const Comb& comb : combs_) {
    text += comb.collected ? '1' : '0';
  }
  return text;
}

void Honeycombs::Load(const std::string& text) {
  collected_ = 0;
  for (std::size_t i = 0; i < combs_.size(); ++i) {
    combs_[i].collected = i < text.size() && text[i] == '1';
    collected_ += combs_[i].collected ? 1 : 0;
  }
}

}  // namespace bibo::scene
