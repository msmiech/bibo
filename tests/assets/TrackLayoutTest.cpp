#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <set>
#include <utility>
#include <vector>

#include "Physics/Physics.hpp"
#include "Scene/GameRules.hpp"
#include "Scene/Salmon.hpp"
#include "TestSupport.hpp"
#include "Util/Math.hpp"
#include "World/Chunk.hpp"
#include "World/Landmarks.hpp"
#include "World/TrackLayout.hpp"
#include "World/TrackPath.hpp"
#include "World/Vegetation.hpp"
#include "World/WorldGenerator.hpp"

using bibo::math::Flat;
using bibo::test::SharedWorldGenerator;
using bibo::world::Instance;
using bibo::world::Landmarks;
using bibo::world::Model;
using bibo::world::PointOfInterest;
using bibo::world::TrackLayout;
using bibo::world::TrackPath;
using bibo::world::WorldGenerator;
using glm::vec2;
using glm::vec3;

namespace {
/**
 * What stands there stands on dry ground, not on the trail, not in a cave and
 * not in an object of the track
 */
void CheckBesideTrail(const WorldGenerator& world, vec2 position,
                      float radius) {
  CAPTURE(position, radius);
  const TrackPath::Nearest nearest = world.GetPath().FindNearest(position);
  REQUIRE(nearest.found);
  CHECK(std::abs(nearest.trail_lateral) - radius >=
        TrackPath::kTrailHalfWidth + TrackLayout::kTrailClearance - 0.01f);
  CHECK(world.Height(position) > world.GetSeaLevel() + 0.2f);
  CHECK(std::abs(world.Height(position) - nearest.floor_height) < 1.5f);
  for (const bibo::world::KeepClear& object : world.GetKeepClear()) {
    CHECK(glm::distance(position, Flat(object.center)) >=
          object.radius + radius);
  }
}

float AlongLap(float a, float b, float length) {
  const float apart = std::abs(a - b);
  return std::min(apart, length - apart);
}
}  // namespace

TEST_CASE("Every checkpoint of the race has a gate of two stones",
          "[assets][world][layout]") {
  const WorldGenerator& world = SharedWorldGenerator();
  const std::vector<TrackLayout::Gate>& gates = world.GetLayout().GetGates();
  REQUIRE(gates.size() == bibo::scene::rules::kCheckpointCount);
  const float radius =
      TrackLayout::kGateStoneScale * ModelRadius(Model::kStoneStanding);
  for (std::size_t i = 0; i < gates.size(); ++i) {
    CAPTURE(i);
    const TrackLayout::Gate& gate = gates[i];
    CheckBesideTrail(world, gate.left, radius);
    CheckBesideTrail(world, gate.right, radius);
    // The trail goes through it, there is a lot of room
    const TrackPath& path = world.GetPath();
    CHECK(path.FindNearest(gate.left).trail_lateral < 0.0f);
    CHECK(path.FindNearest(gate.right).trail_lateral > 0.0f);
    CHECK(glm::distance(gate.left, gate.right) >
          2.0f * TrackPath::kTrailHalfWidth + 2.0f);
    // Who runs through the gate passes the checkpoint
    const vec3 on_trail = path.At(gate.distance).position;
    CHECK(bibo::scene::rules::PassCheckpoint(on_trail, i) == i + 1);
    CHECK((i == 0 || gate.distance > gates[i - 1].distance));
  }
}

TEST_CASE("Signs stand at the outside of the sharp bends and face the runners",
          "[assets][world][layout]") {
  const WorldGenerator& world = SharedWorldGenerator();
  const TrackPath& path = world.GetPath();
  const std::vector<TrackLayout::Sign>& signs = world.GetLayout().GetSigns();
  CHECK(signs.size() >= 4);
  for (const TrackLayout::Sign& sign : signs) {
    CAPTURE(sign.distance, sign.position);
    CheckBesideTrail(world, sign.position, 0.5f);
    const vec2 before = path.At(sign.distance - 14.0f).tangent,
               after = path.At(sign.distance + 14.0f).tangent;
    const float turn = before.x * after.y - before.y * after.x;
    CHECK(sign.left == (turn < 0.0f));
    // The outside of a bend to the left is on the right
    CHECK((path.FindNearest(sign.position).trail_lateral > 0.0f) == sign.left);
    // Ahead of the runners, in their view
    const TrackPath::Sample runner = path.At(sign.distance - 20.0f);
    const vec2 to_sign = glm::normalize(sign.position - Flat(runner.position));
    CHECK(glm::dot(to_sign, runner.tangent) > 0.7f);
    CHECK(glm::dot(to_sign, sign.facing) < -0.95f);
  }
}

TEST_CASE("There is room for the bear and the camera under the fallen trees",
          "[assets][world][layout]") {
  const WorldGenerator& world = SharedWorldGenerator();
  const std::vector<TrackLayout::FallenTree>& trees =
      world.GetLayout().GetFallenTrees();
  REQUIRE_FALSE(trees.empty());
  for (const TrackLayout::FallenTree& tree : trees) {
    CAPTURE(tree.distance);
    // Both ends are in the walls: it does not float
    CHECK(world.Height(Flat(tree.from)) > tree.from.y);
    CHECK(world.Height(Flat(tree.to)) > tree.to.y);
    bool over_trail = false;
    for (float t = 0.0f; t <= 1.0f; t += 0.02f) {
      const vec3 point = glm::mix(tree.from, tree.to, t);
      const TrackPath::Nearest nearest =
          world.GetPath().FindNearest(Flat(point));
      if (std::abs(nearest.trail_lateral) < TrackPath::kTrailHalfWidth + 0.5f) {
        over_trail = true;
        CHECK(point.y - tree.radius - world.Height(Flat(point)) >=
              TrackLayout::kFallenTreeRoom - 0.5f);
      }
    }
    CHECK(over_trail);
  }
}

TEST_CASE("Nothing solid stands on the trail of the race",
          "[assets][world][layout][vegetation]") {
  const WorldGenerator& world = SharedWorldGenerator();
  std::set<std::pair<int, int>> columns;
  for (const TrackPath::Sample& sample : world.GetPath().GetSamples()) {
    for (vec2 offset : {vec2(0.0f), vec2(12.0f, 0.0f), vec2(-12.0f, 0.0f),
                        vec2(0.0f, 12.0f), vec2(0.0f, -12.0f)}) {
      const bibo::world::ChunkKey key = bibo::world::ChunkAt(
          sample.position + vec3(offset.x, 0.0f, offset.y));
      columns.insert({key.x, key.z});
    }
  }
  int gate_stones = 0, solid = 0;
  for (const auto& column : columns) {
    std::vector<bibo::physics::ShapePart> collision;
    for (const Instance& instance :
         Scatter(world, {column.first, column.second},
                 bibo::world::Layer::kLarge, &collision)) {
      const vec3 position(instance.position_scale);
      if (instance.GetModel() == Model::kStoneStanding &&
          world.GetPath().FindNearest(Flat(position)).found) {
        ++gate_stones;
      }
    }
    for (const bibo::physics::ShapePart& part : collision) {
      const TrackPath::Nearest nearest =
          world.GetPath().FindNearest(Flat(part.position));
      if (!nearest.found ||
          part.position.y >
              nearest.floor_height + TrackLayout::kFallenTreeRoom) {
        continue;  // e.g. the fallen trees
      }
      ++solid;
      CAPTURE(part.position, part.radius);
      CHECK(std::abs(nearest.trail_lateral) - part.radius >
            TrackPath::kTrailHalfWidth);
    }
  }
  CHECK(solid > 50);
  CHECK(gate_stones >=
        static_cast<int>(2 * world.GetLayout().GetGates().size() +
                         world.GetLayout().GetSigns().size()));
}

TEST_CASE("The hedgehogs live all around the lap, away from where quests begin",
          "[assets][world][layout][animals]") {
  const WorldGenerator& world = SharedWorldGenerator();
  const TrackPath& path = world.GetPath();
  const std::vector<vec2> homes = world.GetLayout().ChooseHomes(12);
  REQUIRE(homes.size() == 12);
  CHECK(world.GetLayout().ChooseHomes(12) == homes);  // the same every time
  std::vector<float> distances;
  int left = 0;
  for (vec2 home : homes) {
    CAPTURE(home);
    const TrackPath::Nearest nearest = path.FindNearest(home);
    REQUIRE(nearest.found);
    CHECK(std::abs(nearest.trail_lateral) > TrackPath::kTrailHalfWidth);
    CHECK(world.Height(home) > world.GetSeaLevel() + 0.3f);
    CHECK(AlongLap(nearest.distance, 0.0f, path.GetLength()) >
          TrackLayout::kHomeStartDistance - 2.0f);
    for (const bibo::world::FootPath& foot_path :
         world.GetLandmarks().GetPaths()) {
      if (foot_path.from_track) {
        CHECK(glm::distance(home, Flat(foot_path.points.front())) > 8.0f);
      }
    }
    left += nearest.trail_lateral < 0.0f ? 1 : 0;
    distances.push_back(nearest.distance);
  }
  // On both sides, no crowds and no long stretch without one
  CHECK(left >= 3);
  CHECK(left <= 9);
  std::ranges::sort(distances);
  for (std::size_t i = 1; i < distances.size(); ++i) {
    CAPTURE(distances[i]);
    CHECK(distances[i] - distances[i - 1] > 15.0f);
    CHECK(distances[i] - distances[i - 1] < 110.0f);
  }
}

TEST_CASE("The stretches of the track differ from their neighbors",
          "[assets][world][layout]") {
  const TrackLayout& layout = SharedWorldGenerator().GetLayout();
  std::set<TrackLayout::Character> characters;
  float previous = 0.0f;
  for (const TrackLayout::Gate& gate : layout.GetGates()) {
    CAPTURE(gate.distance);
    const TrackLayout::Character before = layout.CharacterAt(
                                     0.5f * (previous + gate.distance)),
                                 after =
                                     layout.CharacterAt(gate.distance + 1.0f);
    CHECK(before != after);
    characters.insert(before);
    characters.insert(after);
    previous = gate.distance;
  }
  CHECK(characters.size() == 6);
  // Far away from the track the forest is as everywhere
  CHECK(layout.CharacterAt(vec2(5000.0f, 0.0f)) ==
        TrackLayout::Character::kForest);
}

TEST_CASE("The dawn trail leads from the den up to the lookout above the bay",
          "[assets][world][bay]") {
  const WorldGenerator& world = SharedWorldGenerator();
  const Landmarks& landmarks = world.GetLandmarks();
  const PointOfInterest* den = landmarks.Find(PointOfInterest::Kind::kDen);
  const PointOfInterest* lookout =
      landmarks.Find(PointOfInterest::Kind::kLookout);
  const PointOfInterest* bay = landmarks.Find(PointOfInterest::Kind::kBay);
  REQUIRE(den);
  REQUIRE(lookout);
  REQUIRE(bay);
  const float sea = world.GetSeaLevel();

  // Two parts that meet at the lookout
  std::vector<const bibo::world::FootPath*> parts;
  for (const bibo::world::FootPath& path : landmarks.GetPaths()) {
    if (path.dawn_trail) {
      parts.push_back(&path);
    }
  }
  REQUIRE(parts.size() == 2);
  auto near_place = [](vec3 point, const PointOfInterest& place) {
    return glm::distance(Flat(point), Flat(place.position)) < place.radius;
  };
  CHECK(near_place(parts[0]->points.front(), *den));
  CHECK(near_place(parts[0]->points.back(), *lookout));
  CHECK(near_place(parts[1]->points.front(), *lookout));
  CHECK(near_place(parts[1]->points.back(), *bay));
  // A walk, not a hike
  CHECK(parts[0]->points.size() > 100);
  CHECK(parts[0]->points.size() < 300);

  // The bay: water between its shores, open to the sea, deep enough to swim
  const vec2 out = WorldGenerator::GetBayDirection(), across(-out.y, out.x);
  const vec2 sand = Flat(bay->position);
  int water = 0;
  for (float away = 12.0f; away < 80.0f; away += 4.0f) {
    water += world.Height(sand + away * out) < sea ? 1 : 0;
  }
  CHECK(water >= 15);
  CHECK(world.Height(sand + 45.0f * out) < sea - 1.5f);
  // ... with land on both sides of the water
  for (float side : {-1.0f, 1.0f}) {
    bool land = false;
    for (float along = 20.0f; along < 110.0f; along += 2.0f) {
      land = land ||
             world.Height(sand + 35.0f * out + side * along * across) > sea;
    }
    CAPTURE(side);
    CHECK(land);
  }

  // The view from the edge of the lookout: the ground hides neither the beach
  // of the bay and the water in it nor the sea where the sun rises
  const vec2 edge = Flat(lookout->position) +
                    6.5f * glm::normalize(sand - Flat(lookout->position));
  const vec3 eye(edge.x, world.Height(edge) + 1.6f, edge.y);
  auto sees = [&](vec3 target) {
    for (float t = 0.01f; t < 0.98f; t += 0.005f) {
      const vec3 point = glm::mix(eye, target, t);
      if (world.Height(Flat(point)) > point.y) {
        return false;
      }
    }
    return true;
  };
  for (float away : {0.0f, 20.0f, 40.0f, 60.0f}) {
    const vec2 at = sand + away * out;
    CAPTURE(away);
    CHECK(sees(vec3(at.x, std::max(world.Height(at), sea) + 0.2f, at.y)));
  }
  CHECK(sees(eye + vec3(400.0f, -10.0f, 0.0f)));
}

TEST_CASE("No tree hides the view from the lookout",
          "[assets][world][bay][vegetation]") {
  const WorldGenerator& world = SharedWorldGenerator();
  const Landmarks& landmarks = world.GetLandmarks();
  const PointOfInterest* lookout =
      landmarks.Find(PointOfInterest::Kind::kLookout);
  const PointOfInterest* bay = landmarks.Find(PointOfInterest::Kind::kBay);
  REQUIRE(lookout);
  REQUIRE(bay);
  const vec2 hill = Flat(lookout->position);
  // The line to the bay is just free, behind the lookout trees are as high as
  // they want to be
  const vec2 half = glm::mix(hill, Flat(bay->position), 0.5f);
  CHECK(landmarks.ViewCeiling(half) <
        0.5f * (lookout->position.y + bay->position.y) + 2.0f);
  CHECK(landmarks.ViewCeiling(hill - 30.0f * lookout->facing) > 1000.0f);

  int trees = 0, below = 0;
  const bibo::world::ChunkKey middle = bibo::world::ChunkAt(lookout->position);
  for (int dx = -1; dx <= 3; ++dx) {
    for (int dz = -4; dz <= 1; ++dz) {
      for (const Instance& instance :
           Scatter(world, {middle.x + dx, middle.z + dz},
                   bibo::world::Layer::kLarge, nullptr)) {
        if (instance.GetModel() > Model::kPine) {
          continue;
        }
        const vec3 foot(instance.position_scale);
        const float ceiling = landmarks.ViewCeiling(Flat(foot));
        CAPTURE(foot);
        ++trees;
        below += ceiling < 1000.0f ? 1 : 0;
        CHECK(foot.y +
                  instance.position_scale.w * ModelHeight(instance.GetModel()) <
              ceiling + 0.5f);
      }
    }
  }
  CHECK(trees > 20);
  CHECK(below > 0);  // it is not a bare slope
}
