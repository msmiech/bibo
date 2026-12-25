#include "OpenSea.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "../Util/Math.hpp"

namespace bibo::scene {

using glm::quat;
using glm::vec2;
using glm::vec3;
using math::Flat;
using math::kUp;
using Type = Happening::Type;

namespace {
const char* const kLetters[OpenSea::kLetterCount] = {
    "Day 1. My ship met an iceberg. The iceberg won. I am writing this on a "
    "rather comfortable piece of ice. - Captain Pelle",
    "Day 4. When I paddle out far enough, the dolphins come and play. They are "
    "good company, but they never bring any biscuits.",
    "Day 9. The old whale again! She blows just off the coast and always looks "
    "as if she just remembered a joke.",
    "Day 15. Everything that shines is in my chest now, on the ice floe "
    "farthest from the island. Who would ever swim out there?",
    "Day 21. A ferry! There is no room for the chest, so it belongs to whoever "
    "finds my letters. The lock? Just say please. - Captain Pelle"};

const vec3 kGold(1.0f, 0.66f, 0.12f), kGlint(0.75f, 0.95f, 1.0f);
// A bottle sparkles this often, seen from this far
const float kGlintInterval = 0.5f, kGlintDistance = 130.0f;
// The drifting bottles are this far from their floe towards the coast, and
// drift around there
const float kDrift = 13.0f, kDriftRadius = 2.5f;
const float kLidTime = 1.1f;

// The dolphins circle around the bear at these distances with this speed (m/s),
// coming from and leaving to kPodFar
const float kPodRadius = 6.5f, kPodSpacing = 1.7f, kPodFar = 45.0f;
const float kPodSpeed = 7.5f, kPodTravelTime = 5.0f;
// They leap: highest and lowest point of the middle of a dolphin above the
// water, seconds from leap to leap
const float kLeapTop = 1.5f, kLeapBottom = -1.5f, kLeapTime = 2.7f;
// Where the water is shallower than this they stay out of sight
const float kPodDepth = 2.5f;
}  // namespace

const char* OpenSea::GetLetter(int letter) {
  return kLetters[std::clamp(letter, 0, kLetterCount - 1)];
}

OpenSea::OpenSea(std::vector<places::Floe> floes, Sea sea)
    : floes_(std::move(floes)), sea_(std::move(sea)), dolphins_(kDolphinCount) {
  // A letter at every floe but the last one: every other bottle lies on the
  // ice, the others drift between the floe and the island
  for (std::size_t i = 0; i + 1 < floes_.size() && i < kLetterCount; ++i) {
    const places::Floe& floe = floes_[i];
    Bottle bottle;
    bottle.drifting = i % 2 == 0;
    if (bottle.drifting) {
      const vec2 to_coast = floe.to_coast * (floe.radius + kDrift);
      bottle.place = floe.center + vec3(to_coast.x, 0.0f, to_coast.y);
    } else {
      bottle.place = floe.center + kUp * (kFloeTop * floe.radius + 0.12f);
    }
    bottles_.push_back(bottle);
  }
  if (!floes_.empty()) {
    const places::Floe& last = floes_.back();
    chest_ = last.center + kUp * (kFloeTop * last.radius - 0.03f);
    chest_yaw_ = std::atan2(last.to_coast.x, last.to_coast.y);
  }
}

void OpenSea::Reset() {
  pod_ = Pod::kAway;
  pod_time_ = kDolphinPause;
  swim_time_ = 0.0f;
  chest_touched_ = false;
  for (Dolphin& dolphin : dolphins_) {
    dolphin = Dolphin();
  }
  wakes_.clear();
}

int OpenSea::GetLettersFound() const {
  return static_cast<int>(std::ranges::count_if(
      bottles_, [](const Bottle& bottle) { return bottle.found; }));
}

vec3 OpenSea::GetBottlePosition(int index) const {
  const Bottle& bottle = bottles_[index];
  if (!bottle.drifting) {
    return bottle.place;
  }
  const float phase = 0.12f * time_ + static_cast<float>(index);
  vec3 position = bottle.place + kDriftRadius * vec3(std::cos(phase), 0.0f,
                                                     std::sin(1.3f * phase));
  position.y = sea_.surface(Flat(position)) + 0.03f;
  return position;
}

quat OpenSea::GetBottleRotation(int index) const {
  const float phase = time_ + 2.1f * static_cast<float>(index);
  if (!bottles_[index].drifting) {
    // It lies on its side
    return glm::angleAxis(static_cast<float>(index), kUp) *
           glm::angleAxis(1.45f, math::kLeft);
  }
  // It floats with its neck up and rocks with the waves
  return glm::angleAxis(0.35f * phase, kUp) *
         glm::angleAxis(0.45f + 0.3f * std::sin(1.6f * phase), math::kLeft);
}

quat OpenSea::GetChestRotation() const {
  return glm::angleAxis(chest_yaw_, kUp);
}

void OpenSea::UpdateBottles(float time_delta, const Situation& situation,
                            Effects& effects,
                            std::vector<Happening>& happenings) {
  for (std::size_t i = 0; i < bottles_.size(); ++i) {
    Bottle& bottle = bottles_[i];
    if (bottle.found) {
      continue;
    }
    const vec3 position = GetBottlePosition(static_cast<int>(i));
    const float away = distance(position, situation.bear);
    bottle.glint -= time_delta;
    if (bottle.glint <= 0.0f && away < kGlintDistance) {
      // Larger when it is far away, so that it can be seen from the beach
      bottle.glint = kGlintInterval;
      Effects::Particle glint;
      glint.shape = Effects::Shape::kSpark;
      glint.position = position + kUp * 0.45f;
      glint.color = kGlint;
      glint.glow = 1.0f;
      glint.start_size = 0.02f;
      glint.end_size = 0.3f + 0.012f * away;
      glint.lifetime = 0.7f;
      glint.spin = 1.2f;
      effects.Add(glint);
    }
    if (situation.can_collect && away < kBottleReach) {
      bottle.found = true;
      happenings.push_back({Type::kLetter, 1.0f, GetLettersFound() - 1});
      effects.Burst(position + kUp * 0.3f, kGlint, 22, 5.0f);
      effects.Ring(position + kUp * 0.3f, kGlint, 1.6f, false);
    }
  }
}

void OpenSea::UpdateChest(float time_delta, const Situation& situation,
                          Effects& effects,
                          std::vector<Happening>& happenings) {
  if (!HasChest()) {
    return;
  }
  const float away = distance(chest_, situation.bear);
  if (!chest_opened_ && situation.can_collect && away < kChestReach) {
    if (GetLettersFound() == GetLetterCount()) {
      chest_opened_ = true;
      happenings.push_back({Type::kChestOpened});
      effects.Confetti(chest_ + kUp * 0.6f, 90);
      effects.Ring(chest_ + kUp * 0.6f, kGold, 4.0f, false);
    } else if (!chest_touched_) {
      chest_touched_ = true;
      happenings.push_back({Type::kChestLocked, 1.0f, GetLettersFound()});
    }
  }
  if (away > 3.0f * kChestReach) {
    chest_touched_ = false;
  }
  if (chest_opened_) {
    if (lid_ < 1.0f) {
      // The gold flies out while the lid opens
      effects.Burst(chest_ + kUp * 0.6f, kGold, 3, 6.0f);
    }
    lid_ = std::min(1.0f, lid_ + time_delta / kLidTime);
  }
}

void OpenSea::UpdateDolphins(float time_delta, const Situation& situation,
                             Effects& effects,
                             std::vector<Happening>& happenings) {
  const bool deep =
      situation.swimming && sea_.depth(Flat(situation.bear)) > kDolphinDepth;
  swim_time_ = deep ? swim_time_ + time_delta : 0.0f;
  pod_time_ += time_delta;
  switch (pod_) {
    case Pod::kAway:
      if (pod_time_ > kDolphinPause && swim_time_ > kDolphinWait) {
        pod_ = Pod::kComing;
        pod_time_ = 0.0f;
        pod_radius_ = kPodFar;
        happenings.push_back({Type::kDolphins});
      } else {
        for (Dolphin& dolphin : dolphins_) {
          dolphin.visible = false;
        }
        return;
      }
      break;
    case Pod::kComing:
      if (pod_time_ > kPodTravelTime) {
        pod_ = Pod::kHere;
      }
      break;
    case Pod::kHere:
      if (pod_time_ > kDolphinStay || !situation.swimming) {
        pod_ = Pod::kLeaving;
        pod_time_ = 0.0f;
      }
      break;
    case Pod::kLeaving:
      if (pod_time_ > kPodTravelTime) {
        pod_ = Pod::kAway;
        pod_time_ = 0.0f;
      }
      break;
  }
  const bool close = pod_ == Pod::kComing || pod_ == Pod::kHere;
  pod_radius_ = math::Approach(pod_radius_, close ? kPodRadius : kPodFar,
                               close ? 0.8f : 1.6f, time_delta);
  pod_angle_ += kPodSpeed / std::max(pod_radius_, kPodRadius) * time_delta;

  for (int i = 0; i < kDolphinCount; ++i) {
    Dolphin& dolphin = dolphins_[i];
    const float n = static_cast<float>(i);
    const float angle = pod_angle_ - 0.55f * n;
    const float radius = pod_radius_ + kPodSpacing * n;
    const vec3 out(std::cos(angle), 0.0f, std::sin(angle));
    vec3 position = situation.bear + out * radius;
    const vec2 at = Flat(position);
    // Not where it is too shallow or under a floe
    bool room = sea_.depth(at) > kPodDepth;
    for (const places::Floe& floe : floes_) {
      room = room && distance(Flat(floe.center), at) > floe.radius + 2.0f;
    }
    const float surface = sea_.surface(at);
    // Every one leaps in its turn
    const float phase = math::kTau * (time_ / kLeapTime +
                                      n / static_cast<float>(kDolphinCount));
    const float middle = 0.5f * (kLeapTop + kLeapBottom);
    const float swing = 0.5f * (kLeapTop - kLeapBottom);
    const float height = middle + swing * std::sin(phase);
    const float climb = swing * std::cos(phase) * math::kTau / kLeapTime;
    position.y = surface + height;
    const vec3 along(-out.z, 0.0f, out.x);
    const vec3 direction = normalize(along * kPodSpeed + kUp * climb);
    const vec3 left = normalize(cross(kUp, direction));

    const bool was_in_air = dolphin.in_air;
    dolphin.visible = room && pod_radius_ < 0.9f * kPodFar;
    dolphin.position = position;
    dolphin.rotation =
        quat_cast(glm::mat3(left, cross(direction, left), direction));
    // The tail follows the back: up while it dives in
    dolphin.bend = 0.45f * std::sin(phase + 0.8f);
    dolphin.in_air = height > 0.0f;
    if (dolphin.visible && dolphin.in_air != was_in_air) {
      const vec3 splash(position.x, surface, position.z);
      effects.Spray(splash, dolphin.in_air ? 0.3f : 0.5f);
      wakes_.push_back({at, 0.6f, 0.12f});
    }
  }
}

void OpenSea::Update(float time_delta, const Situation& situation,
                     Effects& effects, std::vector<Happening>& happenings) {
  if (time_delta <= 0.0f) {
    return;
  }
  time_ += time_delta;
  UpdateBottles(time_delta, situation, effects, happenings);
  UpdateChest(time_delta, situation, effects, happenings);
  UpdateDolphins(time_delta, situation, effects, happenings);
}

std::vector<OpenSea::Wake> OpenSea::TakeWakes() {
  return std::exchange(wakes_, {});
}

std::string OpenSea::SaveLetters() const {
  std::string text;
  for (const Bottle& bottle : bottles_) {
    text += bottle.found ? '1' : '0';
  }
  return text;
}

void OpenSea::Load(const std::string& letters, bool chest_opened) {
  for (std::size_t i = 0; i < bottles_.size(); ++i) {
    bottles_[i].found = i < letters.size() && letters[i] == '1';
  }
  chest_opened_ = chest_opened;
  lid_ = chest_opened ? 1.0f : 0.0f;
}

}  // namespace bibo::scene
