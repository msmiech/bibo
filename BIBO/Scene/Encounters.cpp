#include "Encounters.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "../Util/Math.hpp"

namespace bibo::scene {

using glm::vec2;
using glm::vec3;
using math::Flat;
using math::kUp;
using Type = Happening::Type;

namespace {
const vec3 kStarColor(1.0f, 0.82f, 0.35f), kFireflyColor(0.75f, 1.0f, 0.2f);
// No room for the one that was chosen: it tries again after this time
const float kRetry = 4.0f;
const float kStarFloat = 1.1f;  // above the ground
// The fireflies fly this fast (m/s) this high above the ground
const float kFireflySpeed = 13.0f, kFireflyHeight = 1.7f;
// They lead over ground that rises at most this much per metre
const float kFireflySlope = 1.1f;
const float kWhaleSpeed = 1.8f;
const float kWhaleRiseTime = 2.5f, kWhaleDiveTime = 5.0f;
// When it blows
const float kBlows[] = {2.8f, 6.0f, 9.2f};
}  // namespace

Encounters::Encounters(Island island, std::uint32_t seed)
    : island_(std::move(island)), seed_(seed), random_(seed) {}

void Encounters::Reset() {
  random_.seed(seed_);
  kind_ = last_ = Kind::kNone;
  next_ = kFirst;
  time_ = effect_time_ = 0.0f;
}

void Encounters::End() {
  last_ = kind_;
  kind_ = Kind::kNone;
  next_ = math::Uniform(random_, kMinPause, kMaxPause);
}

bool Encounters::PlaceStar(const Situation& situation) {
  const vec2 heading = Flat(situation.heading);
  const float ahead = std::atan2(heading.y, heading.x);
  for (int attempt = 0; attempt < 24; ++attempt) {
    // Ahead of the bear, so that it sees the star fall
    const float angle = ahead + math::Uniform(random_, -0.9f, 0.9f);
    const float away =
        math::Uniform(random_, kStarMinDistance, kStarMaxDistance);
    const vec2 at =
        Flat(situation.bear) + away * vec2(std::cos(angle), std::sin(angle));
    float height;
    if (island_.walkable(at, height)) {
      target_ = vec3(at.x, height + kStarFloat, at.y);
      const vec2 aside =
          26.0f * vec2(std::cos(angle + 1.3f), std::sin(angle + 1.3f));
      from_ = target_ + vec3(aside.x, 70.0f, aside.y);
      position_ = from_;
      return true;
    }
  }
  return false;
}

bool Encounters::PlaceFireflies(const Situation& situation) {
  vec3 honeycomb;
  if (!island_.honeycomb(situation.bear, honeycomb)) {
    return false;
  }
  const vec2 from = Flat(situation.bear), to = Flat(honeycomb);
  const float away = distance(from, to);
  if (away > kFireflyRange || away < 2.0f * kFireflyLead) {
    return false;
  }
  // A way that the bear can follow
  float last = island_.surface(from);
  for (float walked = 2.0f; walked < away; walked += 2.0f) {
    const float height = island_.surface(glm::mix(from, to, walked / away));
    if (std::abs(height - last) > 2.0f * kFireflySlope) {
      return false;
    }
    last = height;
  }
  target_ = honeycomb;
  position_ = situation.bear + kUp * 0.8f;
  return true;
}

bool Encounters::PlaceWhale(const Situation& situation) {
  for (int attempt = 0; attempt < 30; ++attempt) {
    const float angle = math::Uniform(random_, 0.0f, math::kTau);
    const float away =
        math::Uniform(random_, kWhaleMinDistance, kWhaleMaxDistance);
    const vec2 out(std::cos(angle), std::sin(angle));
    const vec2 at = Flat(situation.bear) + away * out;
    if (!island_.deep_water(at)) {
      continue;
    }
    vec3 place(at.x, island_.surface(at), at.y);
    if (!island_.sight(situation.bear + kUp, place + kUp * 2.0f)) {
      continue;
    }
    // It swims across the view
    direction_ = vec3(-out.y, 0.0f, out.x);
    if (!island_.deep_water(at + Flat(direction_) * kWhaleTime * kWhaleSpeed)) {
      direction_ = -direction_;
    }
    position_ = place;
    return true;
  }
  return false;
}

bool Encounters::Start(Kind kind, const Situation& situation,
                       std::vector<Happening>& happenings) {
  bool placed = false;
  switch (kind) {
    case Kind::kStar:
      placed = PlaceStar(situation);
      break;
    case Kind::kFireflies:
      placed = PlaceFireflies(situation);
      break;
    case Kind::kWhale:
      placed = PlaceWhale(situation);
      break;
    case Kind::kNone:
      break;
  }
  if (!placed) {
    return false;
  }
  kind_ = kind;
  time_ = effect_time_ = 0.0f;
  blows_ = 0;
  if (kind == Kind::kStar) {
    happenings.push_back({Type::kStarFalls});
  } else if (kind == Kind::kFireflies) {
    happenings.push_back({Type::kFireflies});
  }
  return true;
}

void Encounters::UpdateStar(float time_delta, const Situation& situation,
                            Effects& effects,
                            std::vector<Happening>& happenings) {
  const bool landed_before = time_ - time_delta >= kStarFall;
  if (!HasLanded()) {
    const vec3 last = position_;
    position_ = glm::mix(from_, target_, time_ / kStarFall);
    // Its tail: as many sparks for every metre, however long the frame was
    const float length = distance(last, position_);
    for (float along = 0.0f; along < length; along += 1.2f) {
      Effects::Particle spark;
      spark.position = glm::mix(last, position_, along / length);
      spark.color = kStarColor;
      spark.glow = 1.0f;
      spark.opacity = 0.7f;
      spark.start_size = 0.75f;
      spark.end_size = 0.05f;
      spark.lifetime = 0.9f;
      effects.Add(spark);
    }
    return;
  }
  position_ = target_ + kUp * (0.12f * std::sin(2.0f * time_));
  if (!landed_before) {
    happenings.push_back({Type::kStarLands});
    effects.Burst(target_, kStarColor, 45, 9.0f);
    effects.Ring(target_ - kUp * (kStarFloat - 0.15f), kStarColor, 5.0f, true);
  }
  // It rises as a column of sparks that can be seen from afar
  effect_time_ += time_delta;
  if (effect_time_ > 0.07f) {
    effect_time_ = 0.0f;
    Effects::Particle spark;
    spark.shape = Effects::Shape::kSpark;
    const float around = math::Uniform(random_, 0.0f, math::kTau);
    spark.position =
        position_ + 0.4f * vec3(std::cos(around), 0.0f, std::sin(around));
    spark.velocity = kUp * math::Uniform(random_, 2.0f, 5.0f);
    spark.color = kStarColor;
    spark.glow = 1.0f;
    spark.start_size = 0.3f;
    spark.end_size = 0.04f;
    spark.lifetime = 2.2f;
    effects.Add(spark);
  }
  if (situation.roaming && distance(position_, situation.bear) < kStarReach) {
    happenings.push_back({Type::kStarFound});
    effects.Burst(position_, kStarColor, 50, 8.0f);
    effects.Ring(position_, kStarColor, 3.0f, false);
    End();
  } else if (GetStarTimeLeft() <= 0.0f) {
    effects.Burst(position_, kStarColor, 8, 2.0f);
    End();
  }
}

void Encounters::UpdateFireflies(float time_delta, const Situation& situation,
                                 Effects& effects,
                                 std::vector<Happening>& happenings) {
  vec3 closest;
  // Someone else led the bear there, or it is there now
  const bool left =
      island_.honeycomb(target_, closest) && distance(closest, target_) < 1.0f;
  if (!left) {
    if (distance(Flat(situation.bear), Flat(target_)) < 6.0f) {
      happenings.push_back({Type::kFireflies, 1.0f, 1});
      effects.Burst(target_, kFireflyColor, 25, 4.0f);
    }
    End();
    return;
  }
  if (time_ > kFireflyTime) {
    End();
    return;
  }
  const vec2 at = Flat(position_), goal = Flat(target_);
  const vec2 way = goal - at;
  const float away = length(way);
  const float behind = distance(Flat(situation.bear), at);
  if (behind < kFireflyLead && away > 0.5f) {
    const vec2 next =
        at + way / away * std::min(kFireflySpeed * time_delta, away);
    position_.x = next.x;
    position_.z = next.y;
  }
  const float height = island_.surface(Flat(position_)) + kFireflyHeight;
  position_.y = math::Approach(position_.y, height, 0.15f, time_delta);

  // Every firefly on its own way around the middle of the swarm
  effect_time_ += time_delta;
  if (effect_time_ > 0.03f) {
    effect_time_ = 0.0f;
    for (int i = 0; i < 6; ++i) {
      const float n = static_cast<float>(i);
      const float t = time_ * (1.3f + 0.17f * n) + 2.4f * n;
      Effects::Particle light;
      light.position =
          position_ + vec3(1.1f * std::cos(t), 0.6f * std::sin(1.7f * t + n),
                           1.1f * std::sin(1.2f * t));
      light.color = kFireflyColor;
      light.glow = 1.0f;
      light.start_size = 0.15f;
      light.end_size = 0.03f;
      light.opacity = 0.6f;
      light.lifetime = 0.22f;
      effects.Add(light);
    }
  }
}

float Encounters::GetWhaleRise() const {
  return math::Smooth(time_ / kWhaleRiseTime) *
         (1.0f - math::Smooth((time_ - (kWhaleTime - 0.55f * kWhaleDiveTime)) /
                              (0.55f * kWhaleDiveTime)));
}

float Encounters::GetWhalePitch() const {
  // Its back bends down first, then the flukes come up
  return 0.75f * math::Smooth((time_ - (kWhaleTime - kWhaleDiveTime)) / 3.0f);
}

void Encounters::UpdateWhale(float time_delta, Effects& effects,
                             std::vector<Happening>& happenings) {
  position_ += direction_ * (kWhaleSpeed * time_delta);
  position_.y = island_.surface(Flat(position_));
  if (blows_ < static_cast<int>(std::size(kBlows)) && time_ >= kBlows[blows_]) {
    if (blows_ == 0) {
      happenings.push_back({Type::kWhale});
    }
    ++blows_;
    effect_time_ = 0.9f;
  }
  // The blow: a tall cloud of mist out of the top of its head
  effect_time_ -= time_delta;
  if (effect_time_ > 0.0f) {
    const vec3 hole = position_ + direction_ * (0.62f * kWhaleScale) +
                      kUp * (0.12f * kWhaleScale);
    for (int i = 0; i < 5; ++i) {
      Effects::Particle mist;
      mist.position = hole;
      mist.velocity = vec3(math::Uniform(random_, -0.9f, 0.9f),
                           math::Uniform(random_, 6.0f, 12.0f),
                           math::Uniform(random_, -0.9f, 0.9f));
      mist.color = vec3(0.85f, 0.93f, 1.0f);
      mist.opacity = 0.5f;
      mist.start_size = 0.3f;
      mist.end_size = math::Uniform(random_, 1.0f, 1.9f);
      mist.lifetime = math::Uniform(random_, 1.0f, 1.9f);
      mist.drag = 1.5f;
      mist.gravity = 2.5f;
      effects.Add(mist);
    }
  }
  if (time_ >= kWhaleTime) {
    effects.Spray(position_ - direction_ * (0.7f * kWhaleScale), 1.0f);
    End();
  }
}

void Encounters::Update(float time_delta, const Situation& situation,
                        Effects& effects, std::vector<Happening>& happenings) {
  if (time_delta <= 0.0f) {
    return;
  }
  if (kind_ == Kind::kNone) {
    if (!situation.roaming) {
      return;
    }
    next_ -= time_delta;
    if (next_ > 0.0f) {
      return;
    }
    // Not the same one twice in a row, if there is another one
    const int first = static_cast<int>(random_() % kKindCount);
    for (int i = 0; i < kKindCount; ++i) {
      const Kind kind = static_cast<Kind>(1 + (first + i) % kKindCount);
      if (kind != last_ && Start(kind, situation, happenings)) {
        return;
      }
    }
    if (last_ == Kind::kNone || !Start(last_, situation, happenings)) {
      next_ = kRetry;
    }
    return;
  }
  time_ += time_delta;
  switch (kind_) {
    case Kind::kStar:
      UpdateStar(time_delta, situation, effects, happenings);
      break;
    case Kind::kFireflies:
      UpdateFireflies(time_delta, situation, effects, happenings);
      break;
    case Kind::kWhale:
      UpdateWhale(time_delta, effects, happenings);
      break;
    case Kind::kNone:
      break;
  }
}

}  // namespace bibo::scene
