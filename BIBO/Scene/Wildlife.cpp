#include "Wildlife.hpp"

#include <algorithm>
#include <cmath>

#include "../Util/Math.hpp"
#include "../World/Noise.hpp"

namespace bibo::scene {

using math::Flat;

namespace {
/**
 * How the dens of a kind are spread over the cells: a few random points of
 * every cell are tried, the ones where the kind can live become dens
 */
struct Spread {
  int tries;     // points looked at per cell
  int dens;      // at most this many dens per cell
  float chance;  // that a point is looked at at all
};
const Spread kSpreads[Wildlife::kKindCount] = {
    {4, 2, 0.85f},  // squirrels: all over the forest
    {3, 1, 0.5f},   // badgers: one here and there
    {8, 3, 1.0f}};  // seagulls: in groups, the shore is narrow
const std::uint32_t kSeed = 90210u;

std::uint64_t CellKey(int x, int z) {
  return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) << 32) |
         static_cast<std::uint32_t>(z);
}

template <typename Animal>
void Warn(std::vector<Animal>& animals, glm::vec3 bear, float distance) {
  for (Animal& frightened : animals) {
    if (!frightened.TakeAlarm()) {
      continue;
    }
    for (Animal& other : animals) {
      if (&other != &frightened && other.IsVisible() &&
          glm::distance(Flat(other.GetPosition()),
                        Flat(frightened.GetPosition())) < distance) {
        other.Alarm(bear);
      }
    }
  }
}
}  // namespace

Wildlife::Wildlife(Island island) : island_(std::move(island)) {
  for (std::size_t i = 0; i < kSquirrelCount; ++i) {
    squirrels_.emplace_back(island_.ground, island_.path, island_.trees);
    residents_.push_back({Kind::kSquirrel, i});
  }
  for (std::size_t i = 0; i < kBadgerCount; ++i) {
    badgers_.emplace_back(island_.ground, island_.path);
    residents_.push_back({Kind::kBadger, i});
  }
  for (std::size_t i = 0; i < kSeagullCount; ++i) {
    seagulls_.emplace_back(island_.shore, island_.surface);
    residents_.push_back({Kind::kSeagull, i});
  }
}

std::vector<Wildlife::Den> Wildlife::DensOfCell(int x, int z) const {
  std::vector<Den> dens;
  for (int kind = 0; kind < kKindCount; ++kind) {
    const Spread& spread = kSpreads[kind];
    int found = 0;
    for (int k = 0; k < spread.tries && found < spread.dens; ++k) {
      std::uint32_t hash = world::noise::Hash(
          x, z, kSeed + static_cast<std::uint32_t>(kind * 7919 + k * 104729));
      world::noise::Random random(hash);
      glm::vec2 point =
          (glm::vec2(static_cast<float>(x), static_cast<float>(z)) +
           glm::vec2(random.Unit(), random.Unit())) *
          kCellSize;
      if (random.Unit() < spread.chance &&
          island_.habitat(static_cast<Kind>(kind), point)) {
        dens.push_back({static_cast<Kind>(kind), point, hash | 1u});
        ++found;
      }
    }
  }
  return dens;
}

std::vector<Wildlife::Den> Wildlife::FindDens(glm::vec2 center, float radius) {
  std::vector<Den> dens;
  int x0 = static_cast<int>(std::floor((center.x - radius) / kCellSize)),
      x1 = static_cast<int>(std::floor((center.x + radius) / kCellSize));
  int z0 = static_cast<int>(std::floor((center.y - radius) / kCellSize)),
      z1 = static_cast<int>(std::floor((center.y + radius) / kCellSize));
  for (int z = z0; z <= z1; ++z) {
    for (int x = x0; x <= x1; ++x) {
      // The dens of a cell are looked for once
      auto cell = cells_.find(CellKey(x, z));
      if (cell == cells_.end()) {
        cell = cells_.emplace(CellKey(x, z), DensOfCell(x, z)).first;
      }
      for (const Den& den : cell->second) {
        if (glm::distance(den.position, center) <= radius) {
          dens.push_back(den);
        }
      }
    }
  }
  std::ranges::sort(dens, [center](const Den& a, const Den& b) {
    return glm::distance(a.position, center) <
           glm::distance(b.position, center);
  });
  return dens;
}

bool Wildlife::IsPresent(const Resident& resident) const {
  switch (resident.kind) {
    case Kind::kSquirrel:
      return squirrels_[resident.index].IsVisible();
    case Kind::kBadger:
      return badgers_[resident.index].IsVisible();
    case Kind::kSeagull:
      return seagulls_[resident.index].IsVisible();
    case Kind::kCount:
      break;
  }
  return false;
}

glm::vec3 Wildlife::PositionOf(const Resident& resident) const {
  switch (resident.kind) {
    case Kind::kSquirrel:
      return squirrels_[resident.index].GetPosition();
    case Kind::kBadger:
      return badgers_[resident.index].GetPosition();
    case Kind::kSeagull:
      return seagulls_[resident.index].GetPosition();
    case Kind::kCount:
      break;
  }
  return glm::vec3(0.0f);
}

bool Wildlife::Settle(Resident& resident, const Den& den) {
  bool settled = false;
  switch (resident.kind) {
    case Kind::kSquirrel:
      settled = squirrels_[resident.index].Settle(den.position, den.id);
      break;
    case Kind::kBadger:
      settled = badgers_[resident.index].Settle(den.position, den.id);
      break;
    case Kind::kSeagull:
      settled = seagulls_[resident.index].Settle(den.position, den.id);
      break;
    case Kind::kCount:
      break;
  }
  if (settled) {
    resident.den = den.id;
    resident.pending = 0.0f;
  }
  return settled;
}

void Wildlife::Leave(Resident& resident) {
  switch (resident.kind) {
    case Kind::kSquirrel:
      squirrels_[resident.index].Leave();
      break;
    case Kind::kBadger:
      badgers_[resident.index].Leave();
      break;
    case Kind::kSeagull:
      seagulls_[resident.index].Leave();
      break;
    case Kind::kCount:
      break;
  }
  resident.den = 0;
  resident.pending = 0.0f;
}

void Wildlife::Advance(Resident& resident, float time_delta,
                       glm::vec3 bear_head) {
  switch (resident.kind) {
    case Kind::kSquirrel:
      squirrels_[resident.index].Watch(bear_head);
      squirrels_[resident.index].Update(time_delta);
      break;
    case Kind::kBadger:
      badgers_[resident.index].Watch(bear_head);
      badgers_[resident.index].Update(time_delta);
      break;
    case Kind::kSeagull:
      seagulls_[resident.index].Watch(bear_head);
      seagulls_[resident.index].Update(time_delta);
      break;
    case Kind::kCount:
      break;
  }
}

void Wildlife::SpreadAlarms(glm::vec3 bear) {
  Warn(squirrels_, bear, kAlarmDistance);
  Warn(badgers_, bear, kAlarmDistance);
  Warn(seagulls_, bear, kFlockDistance);
}

void Wildlife::Census(glm::vec3 bear, const Viewer& viewer) {
  auto noticed = [&](glm::vec3 position) {
    return viewer.sees &&
           glm::distance(position, viewer.position) < kNoticeDistance &&
           viewer.sees(position);
  };
  glm::vec2 center = Flat(bear);
  bool vacancy = false;
  for (Resident& resident : residents_) {
    if (IsPresent(resident)) {
      glm::vec3 position = PositionOf(resident);
      if (glm::distance(Flat(position), center) > kLeaveRadius &&
          !noticed(position)) {
        Leave(resident);
      }
    }
    vacancy = vacancy || !IsPresent(resident);
  }
  if (!vacancy) {
    settled_ = true;
    return;
  }
  for (const Den& den : FindDens(center, kSettleRadius)) {
    bool occupied = false;
    Resident* free = nullptr;
    for (Resident& resident : residents_) {
      bool present = IsPresent(resident);
      occupied = occupied || (present && resident.den == den.id);
      if (!present && resident.kind == den.kind && !free) {
        free = &resident;
      }
    }
    if (occupied || !free) {
      continue;
    }
    if (settled_) {
      // Only where the bear and the camera do not see it appear
      glm::vec3 position(den.position.x, island_.surface(den.position),
                         den.position.y);
      if (glm::distance(den.position, center) < kMinSettleDistance ||
          noticed(position)) {
        continue;
      }
    }
    Settle(*free, den);
  }
  settled_ = true;
}

void Wildlife::Update(float time_delta, glm::vec3 bear, glm::vec3 bear_head,
                      const Viewer& viewer) {
  updated_count_ = 0;
  if (time_delta <= 0.0f) {
    return;
  }
  ++frame_;
  census_time_ -= time_delta;
  if (!settled_ || census_time_ <= 0.0f) {
    Census(bear, viewer);
    census_time_ = kCensusInterval;
  }
  for (std::size_t i = 0; i < residents_.size(); ++i) {
    Resident& resident = residents_[i];
    if (!IsPresent(resident)) {
      continue;
    }
    resident.pending += time_delta;
    glm::vec3 position = PositionOf(resident);
    // Every frame what is close to the bear or in view, the rest in turns
    bool every_frame =
        glm::distance(Flat(position), Flat(bear)) < kNearDistance ||
        (viewer.sees && viewer.sees(position));
    if (every_frame || (frame_ + static_cast<int>(i)) % kFarInterval == 0) {
      Advance(resident, resident.pending, bear_head);
      resident.pending = 0.0f;
      ++updated_count_;
    }
  }
  SpreadAlarms(bear_head);
}

void Wildlife::Update(float time_delta, glm::vec3 bear, glm::vec3 bear_head) {
  Update(time_delta, bear, bear_head, Viewer());
}

void Wildlife::Reset() {
  for (Resident& resident : residents_) {
    Leave(resident);
  }
  settled_ = false;
  census_time_ = 0.0f;
}

int Wildlife::GetPresentCount() const {
  return static_cast<int>(std::ranges::count_if(
      residents_,
      [this](const Resident& resident) { return IsPresent(resident); }));
}

}  // namespace bibo::scene
