#include "TrackLayout.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

#include "../Util/Math.hpp"
#include "Landmarks.hpp"
#include "Noise.hpp"
#include "Vegetation.hpp"
#include "WorldGenerator.hpp"

namespace bibo::world {

using math::Flat;

namespace {
using Character = TrackLayout::Character;
// The stretches from the start to the first gate, from gate to gate and from
// the last one to the finish: neighbors are different
const Character kCharacters[] = {
    Character::kForest, Character::kPines,    Character::kMeadow,
    Character::kForest, Character::kDeadwood, Character::kMushrooms,
    Character::kPines,  Character::kBoulders, Character::kForest};
// Beside the floor of the track up to here the plants have the character of the
// stretch
const float kCharacterReach = 26.0f;

// Stones stand on ground that is at most this much higher or lower than the
// floor in the middle of the track, and this high above the water
const float kLevelGround = 1.3f, kDryGround = 0.3f;
// Room for the foot paths (and for who sits beside them, e.g. Chonk)
const float kPathRoom = 5.0f;
// Bends: the turn is measured from this far before to this far after a point
const int kTurnReach = 12;
const float kSignSpacing = 50.0f;
// Runners look at a sign from this far before the bend
const float kSignView = 20.0f;
// No sign and no fallen tree this close to the mouth of a cave
const float kCaveRoom = 8.0f;
// The trunk (Model::kLog): half the length of its collision shape and its
// radius at scale 1. Its ends are this deep in the walls.
const float kLogHalfLength = 2.36f, kLogInWall = 1.3f;
const float kLongestSpan = 17.0f;
const float kBoulderSpacing = 8.0f;

glm::vec2 RightOf(glm::vec2 tangent) {
  return glm::vec2(-tangent.y, tangent.x);
}

/**
 * Distance along a closed lap (the shorter way around)
 */
float AlongLap(float a, float b, float length) {
  float apart = std::abs(a - b);
  return std::min(apart, length - apart);
}

float SegmentDistance(glm::vec2 point, glm::vec2 a, glm::vec2 b) {
  glm::vec2 ab = b - a;
  float t = std::clamp(
      glm::dot(point - a, ab) / std::max(glm::dot(ab, ab), 1e-6f), 0.0f, 1.0f);
  return glm::distance(point, a + t * ab);
}

bool NearCave(const WorldGenerator& world, float distance) {
  return std::ranges::any_of(world.GetCaves(), [distance](const Cave& cave) {
    return distance > cave.start - kCaveRoom && distance < cave.end + kCaveRoom;
  });
}
}  // namespace

TrackLayout::TrackLayout(const WorldGenerator& world,
                         const std::vector<glm::vec2>& checkpoints)
    : world_(world) {
  PlaceGates(checkpoints);
  PlaceSigns();
  PlaceFallenTrees();
  PlaceBoulders();
}

bool TrackLayout::IsFree(glm::vec2 position, float radius) const {
  const TrackPath::Nearest nearest = world_.GetPath().FindNearest(position);
  if (!nearest.found ||
      std::abs(nearest.trail_lateral) <
          TrackPath::kTrailHalfWidth + kTrailClearance + radius) {
    return false;
  }
  // Level around it: a stone does not float over an edge or stick in a wall
  for (glm::vec2 offset :
       {glm::vec2(0.0f), glm::vec2(1.0f, 0.0f), glm::vec2(-1.0f, 0.0f),
        glm::vec2(0.0f, 1.0f), glm::vec2(0.0f, -1.0f)}) {
    float height = world_.Height(position + 0.5f * offset);
    if (height < world_.GetSeaLevel() + kDryGround ||
        std::abs(height - nearest.floor_height) > kLevelGround) {
      return false;
    }
  }
  if (world_.GetLandmarks().PathDistance(position) < kPathRoom + radius) {
    return false;
  }
  return std::ranges::none_of(
      world_.GetKeepClear(), [&](const KeepClear& object) {
        return glm::distance(position, Flat(object.center)) <
               object.radius + radius;
      });
}

void TrackLayout::PlaceGates(const std::vector<glm::vec2>& checkpoints) {
  const TrackPath& path = world_.GetPath();
  const float radius = kGateStoneScale * ModelRadius(Model::kStoneStanding);
  for (glm::vec2 checkpoint : checkpoints) {
    const float middle = path.FindNearest(checkpoint).distance;
    // As close to the checkpoint as there is room on both sides, the stones as
    // far apart as the floor allows
    bool found = false;
    for (float shift = 0.0f; shift <= kMaxGateShift && !found; shift += 0.5f) {
      for (float direction : {-1.0f, 1.0f}) {
        const TrackPath::Sample sample = path.At(middle + direction * shift);
        const glm::vec2 right = RightOf(sample.tangent);
        auto stand = [&](float side, float floor, glm::vec2& spot) {
          for (float lateral = floor; lateral > 0.0f; lateral -= 0.25f) {
            spot = Flat(sample.position) + right * (side * lateral);
            if (IsFree(spot, radius)) {
              return true;
            }
          }
          return false;
        };
        Gate gate;
        gate.distance = sample.distance;
        if (stand(-1.0f, sample.floor_left, gate.left) &&
            stand(1.0f, sample.floor_right, gate.right)) {
          gates_.push_back(gate);
          found = true;
          break;
        }
      }
    }
  }
}

void TrackLayout::PlaceSigns() {
  const TrackPath& path = world_.GetPath();
  const std::vector<TrackPath::Sample>& samples = path.GetSamples();
  const int count = static_cast<int>(samples.size());
  // How much the track turns at every sample, positive to the right
  std::vector<float> turns(samples.size(), 0.0f);
  for (int i = 0; i < count; ++i) {
    for (int k = -kTurnReach; k < kTurnReach; ++k) {
      glm::vec2 a = samples[(i + k + count) % count].tangent,
                b = samples[(i + k + 1 + count) % count].tangent;
      turns[i] += std::atan2(a.x * b.y - a.y * b.x, glm::dot(a, b));
    }
  }
  std::vector<int> order(samples.size());
  for (int i = 0; i < count; ++i) {
    order[i] = i;
  }
  std::ranges::stable_sort(order, [&turns](int a, int b) {
    return std::abs(turns[a]) > std::abs(turns[b]);
  });

  // The sharpest bends first
  const float radius = kSignStoneScale * ModelRadius(Model::kStoneStanding);
  std::vector<float> marked;
  for (int i : order) {
    const float distance = samples[i].distance;
    if (std::abs(turns[i]) < glm::radians(kSignTurn)) {
      break;
    }
    if (NearCave(world_, distance) ||
        std::ranges::any_of(marked, [&](float other) {
          return AlongLap(distance, other, path.GetLength()) < kSignSpacing;
        })) {
      continue;
    }
    // At the outside of the bend, as close as possible to where runners look
    // who come up to it
    const TrackPath::Sample before = path.At(distance - kSignView);
    const glm::vec2 eye = Flat(before.position);
    const float outside = turns[i] < 0.0f ? 1.0f : -1.0f;
    Sign sign;
    float straightest = 0.7f;
    for (float along = -4.0f; along <= 14.0f; along += 1.0f) {
      const TrackPath::Sample sample = path.At(distance + along);
      const float floor =
          outside > 0.0f ? sample.floor_right : sample.floor_left;
      for (float lateral = floor + 0.5f; lateral > floor - 2.0f;
           lateral -= 0.5f) {
        const glm::vec2 spot = Flat(sample.position) +
                               RightOf(sample.tangent) * (outside * lateral);
        const float straight =
            glm::dot(glm::normalize(spot - eye), before.tangent);
        if (straight > straightest && IsFree(spot, radius) &&
            KeepsClear(spot, 4.0f)) {
          straightest = straight;
          sign.position = spot;
        }
      }
    }
    if (straightest <= 0.7f) {
      continue;
    }
    sign.distance = distance;
    sign.left = turns[i] < 0.0f;
    sign.facing = glm::normalize(eye - sign.position);
    signs_.push_back(sign);
    marked.push_back(distance);
  }
  std::ranges::sort(signs_, [](const Sign& a, const Sign& b) {
    return a.distance < b.distance;
  });
}

void TrackLayout::PlaceFallenTrees() {
  const TrackPath& path = world_.GetPath();
  // In every stretch of dead wood or boulders one, where the canyon is
  // narrowest
  for (std::size_t s = 0; s + 1 < std::size(kCharacters); ++s) {
    if ((kCharacters[s] != Character::kDeadwood &&
         kCharacters[s] != Character::kBoulders) ||
        s == 0 || s >= gates_.size()) {
      continue;
    }
    float shortest = kLongestSpan;
    FallenTree best;
    for (float distance = gates_[s - 1].distance + 10.0f;
         distance < gates_[s].distance - 10.0f; distance += 1.0f) {
      const TrackPath::Sample sample = path.At(distance);
      const glm::vec2 middle = Flat(sample.position);
      if (NearCave(world_, distance) || !KeepsClear(middle, 9.0f)) {
        continue;
      }
      for (float turn : {-0.35f, 0.0f, 0.35f}) {
        const glm::vec2 across = RightOf(sample.tangent) * std::cos(turn) +
                                 sample.tangent * std::sin(turn);
        // From the middle to the walls at the height of the trunk (it lies a
        // bit thicker the longer it is: the longest radius counts)
        const float height =
            std::max(sample.position.y, world_.GetSeaLevel()) +
            kFallenTreeRoom +
            2.0f * kLogRadius * kLongestSpan / (2.0f * kLogHalfLength);
        float reach[2] = {0.0f, 0.0f};
        for (int side = 0; side < 2; ++side) {
          const float sign = side == 0 ? -1.0f : 1.0f;
          while (reach[side] < kLongestSpan &&
                 world_.Height(middle + across * (sign * reach[side])) <
                     height) {
            reach[side] += 0.25f;
          }
        }
        const float span = reach[0] + reach[1];
        if (span < shortest) {
          shortest = span;
          const glm::vec2 from = middle - across * (reach[0] + kLogInWall),
                          to = middle + across * (reach[1] + kLogInWall);
          best.distance = sample.distance;
          best.from = glm::vec3(from.x, height, from.y);
          best.to = glm::vec3(to.x, height, to.y);
          best.radius =
              kLogRadius * (span + 2.0f * kLogInWall) / (2.0f * kLogHalfLength);
        }
      }
    }
    if (shortest < kLongestSpan) {
      fallen_trees_.push_back(best);
    }
  }
}

void TrackLayout::PlaceBoulders() {
  const TrackPath& path = world_.GetPath();
  int index = 0;
  for (float distance = 0.0f; distance < path.GetLength();
       distance += kBoulderSpacing) {
    if (CharacterAt(distance) != Character::kBoulders) {
      continue;
    }
    // On the left and the right in turns, at the edge of the floor
    noise::Random random(noise::Hash(index, 0, WorldGenerator::kSeed + 500u));
    const float side = index++ % 2 == 0 ? 1.0f : -1.0f;
    const TrackPath::Sample sample =
        path.At(distance + random.Range(-1.5f, 1.5f));
    const float floor = side > 0.0f ? sample.floor_right : sample.floor_left;
    const float scale = random.Range(1.4f, 2.4f);
    const float radius = scale * ModelRadius(Model::kStoneRound);
    for (float lateral = floor + 0.5f; lateral > 0.0f; lateral -= 0.25f) {
      const glm::vec2 spot =
          Flat(sample.position) + RightOf(sample.tangent) * (side * lateral);
      if (IsFree(spot, radius) && KeepsClear(spot, radius + 1.5f)) {
        boulders_.push_back({spot, scale});
        break;
      }
    }
  }
}

Character TrackLayout::CharacterAt(float distance) const {
  std::size_t stretch = 0;
  while (stretch < gates_.size() && gates_[stretch].distance < distance) {
    ++stretch;
  }
  return kCharacters[std::min(stretch, std::size(kCharacters) - 1)];
}

Character TrackLayout::CharacterAt(glm::vec2 position) const {
  if (world_.GetTrack().DistanceInside(position) < 0.0f) {
    return Character::kForest;
  }
  const TrackPath::Nearest nearest = world_.GetPath().FindNearest(position);
  return nearest.found && std::abs(nearest.lateral) <
                              nearest.floor_half_width + kCharacterReach
             ? CharacterAt(nearest.distance)
             : Character::kForest;
}

bool TrackLayout::KeepsClear(glm::vec2 position, float radius) const {
  if (world_.GetTrack().DistanceInside(position) < 0.0f) {
    return true;  // far from the track
  }
  const float stone = kGateStoneScale * ModelRadius(Model::kStoneStanding);
  for (const Gate& gate : gates_) {
    if (glm::distance(position, gate.left) < radius + stone ||
        glm::distance(position, gate.right) < radius + stone) {
      return false;
    }
  }
  for (const Sign& sign : signs_) {
    // Also free: the view from the trail at the arrow
    if (SegmentDistance(position, sign.position,
                        sign.position + 3.0f * sign.facing) < radius + 1.0f) {
      return false;
    }
  }
  for (const FallenTree& tree : fallen_trees_) {
    if (SegmentDistance(position, Flat(tree.from), Flat(tree.to)) <
        radius + tree.radius) {
      return false;
    }
  }
  return std::ranges::none_of(boulders_, [&](const Boulder& boulder) {
    return glm::distance(position, boulder.position) <
           radius + boulder.scale * ModelRadius(Model::kStoneRound);
  });
}

std::vector<glm::vec2> TrackLayout::ChooseHomes(int count) const {
  const TrackPath& path = world_.GetPath();
  const float length = path.GetLength(), sea = world_.GetSeaLevel();
  // The pools: where the floor is under water
  std::vector<float> wet, trailheads;
  for (const TrackPath::Sample& sample : path.GetSamples()) {
    const glm::vec2 right = RightOf(sample.tangent);
    for (float lateral = -sample.floor_left; lateral <= sample.floor_right;
         lateral += 0.75f) {
      if (world_.Height(Flat(sample.position) + right * lateral) < sea) {
        wet.push_back(sample.distance);
        break;
      }
    }
  }
  for (const FootPath& foot_path : world_.GetLandmarks().GetPaths()) {
    if (foot_path.from_track) {
      for (const glm::vec3& point : foot_path.points) {
        TrackPath::Nearest nearest = path.FindNearest(Flat(point));
        if (nearest.found &&
            std::abs(nearest.lateral) < nearest.floor_half_width + kPathRoom) {
          trailheads.push_back(nearest.distance);
        }
      }
    }
  }
  auto apart = [length](const std::vector<float>& places, float distance) {
    float nearest = std::numeric_limits<float>::max();
    for (float place : places) {
      nearest = std::min(nearest, AlongLap(place, distance, length));
    }
    return nearest;
  };

  // Where one could live on either side: on the floor next to the trail, away
  // from its walls
  struct Place {
    float distance;
    glm::vec2 position;
    float side;
  };
  std::vector<Place> places;
  for (const TrackPath::Sample& sample : path.GetSamples()) {
    if (AlongLap(sample.distance, 0.0f, length) < kHomeStartDistance ||
        apart(wet, sample.distance) < kHomePoolDistance ||
        apart(trailheads, sample.distance) < kHomeTrailheadDistance) {
      continue;
    }
    for (float side : {-1.0f, 1.0f}) {
      const float lateral =
          sample.trail_offset + side * (TrackPath::kTrailHalfWidth + 0.8f);
      const float floor = side > 0.0f ? sample.floor_right : sample.floor_left;
      const glm::vec2 spot =
          Flat(sample.position) + RightOf(sample.tangent) * lateral;
      const TrackPath::Nearest nearest = path.FindNearest(spot);
      const float height = world_.Height(spot);
      if (side * lateral > floor - 1.3f || height < sea + 0.5f ||
          std::abs(nearest.trail_lateral) < TrackPath::kTrailHalfWidth + 0.3f ||
          std::abs(height - nearest.floor_height) > 1.2f ||
          !KeepsClear(spot, 2.5f) ||
          std::ranges::any_of(
              world_.GetKeepClear(), [&](const KeepClear& object) {
                return glm::distance(spot, Flat(object.center)) <
                       object.radius + 2.0f;
              })) {
        continue;
      }
      places.push_back({sample.distance, spot, side});
    }
  }

  // Always the place that is furthest from the ones that are taken (and from
  // the start), so they are spread over the whole lap
  std::vector<Place> homes;
  std::vector<float> taken = {0.0f};
  while (static_cast<int>(homes.size()) < count && !places.empty()) {
    const Place* best = nullptr;
    float furthest = -1.0f;
    for (const Place& place : places) {
      // A bit rather on the other side than the closest neighbor
      const Place* neighbor = nullptr;
      for (const Place& home : homes) {
        if (!neighbor ||
            AlongLap(home.distance, place.distance, length) <
                AlongLap(neighbor->distance, place.distance, length)) {
          neighbor = &home;
        }
      }
      const float score =
          apart(taken, place.distance) +
          (neighbor && neighbor->side != place.side ? 2.0f : 0.0f);
      if (score > furthest) {
        furthest = score;
        best = &place;
      }
    }
    homes.push_back(*best);
    taken.push_back(best->distance);
  }
  std::ranges::sort(homes, [](const Place& a, const Place& b) {
    return a.distance < b.distance;
  });
  std::vector<glm::vec2> result;
  result.reserve(homes.size());
  for (const Place& home : homes) {
    result.push_back(home.position);
  }
  return result;
}

}  // namespace bibo::world
