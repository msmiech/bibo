#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <set>
#include <vector>

#include "Resources/SkinnedModel.hpp"
#include "Scene/Badger.hpp"
#include "Scene/BadgerModel.hpp"
#include "Scene/CreatureMeshes.hpp"
#include "Scene/Fur.hpp"
#include "Scene/Seagull.hpp"
#include "Scene/Squirrel.hpp"
#include "Scene/SquirrelModel.hpp"
#include "Scene/Wildlife.hpp"

using bibo::scene::Badger;
using bibo::scene::BadgerModel;
using bibo::scene::CreatureModel;
using bibo::scene::FurryModel;
using bibo::scene::Roamer;
using bibo::scene::Seagull;
using bibo::scene::Squirrel;
using bibo::scene::SquirrelModel;
using bibo::scene::Wildlife;

using glm::vec2;
using glm::vec3;

namespace {
const float kFrame = 1.0f / 60.0f;
const vec3 kNobody(1e6f, 0.0f, 1e6f);

/**
 * Flat ground at y = 2 everywhere
 */
bool Meadow(vec2 /*position*/, float& height) {
  height = 2.0f;
  return true;
}

vec2 Flat(vec3 v) { return vec2(v.x, v.z); }

bool IsFinite(const glm::mat4& matrix) {
  for (int column = 0; column < 4; ++column) {
    for (int row = 0; row < 4; ++row) {
      if (!std::isfinite(matrix[column][row])) {
        return false;
      }
    }
  }
  return true;
}

/**
 * What every model of an animal with fur must be: complete, finite, with unit
 * normals and fur directions, every part with vertices, and fur that grows all
 * over it (except on the eyes and other bare parts)
 */
void CheckFurryModel(const FurryModel& model, int part_count,
                     std::size_t strand_count, const std::set<int>& bare) {
  using bibo::resources::SkinnedModel;
  const std::size_t vertices = model.positions.size();
  REQUIRE(vertices > 0);
  REQUIRE(model.normals.size() == vertices);
  REQUIRE(model.colors.size() == vertices);
  REQUIRE(model.surfaces.size() == vertices);
  REQUIRE(model.parts.size() == vertices);
  REQUIRE(model.combs.size() == vertices);
  REQUIRE(model.blend_parts.size() == vertices);
  REQUIRE(model.blend_weights.size() == vertices);
  REQUIRE(static_cast<int>(model.joints.size()) == part_count);
  REQUIRE(model.indices.size() % 3 == 0);
  for (unsigned int index : model.indices) {
    REQUIRE(index < vertices);
  }
  CHECK(model.spine_triangles.empty());
  CHECK(model.fur_triangles.size() > model.indices.size() / 3);

  int surfaces[7] = {};
  std::vector<int> parts(part_count, 0);
  for (std::size_t v = 0; v < vertices; ++v) {
    // (a vertex that is not a number takes the fur of the whole animal with
    // it: the strands are placed by the area of the triangles)
    REQUIRE(std::isfinite(model.positions[v].x + model.positions[v].y +
                          model.positions[v].z));
    REQUIRE(std::abs(glm::length(model.normals[v]) - 1.0f) < 1e-3f);
    REQUIRE(std::abs(glm::length(model.combs[v]) - 1.0f) < 1e-3f);
    REQUIRE(model.parts[v] >= 0);
    REQUIRE(model.parts[v] < part_count);
    REQUIRE(model.blend_parts[v] >= 0);
    REQUIRE(model.blend_parts[v] < part_count);
    REQUIRE(model.blend_weights[v] >= 0.0f);
    REQUIRE(model.blend_weights[v] <= 1.0f);
    parts[model.parts[v]]++;
    surfaces[static_cast<int>(model.surfaces[v])]++;
  }
  CHECK(surfaces[SkinnedModel::kEye] > 0);
  CHECK(surfaces[SkinnedModel::kNose] > 0);
  CHECK(surfaces[SkinnedModel::kClaw] > 0);
  for (int part = 0; part < part_count; ++part) {
    CAPTURE(part);
    CHECK(parts[part] > 0);
  }

  // The strands are spread over the animal, on every part
  std::vector<bibo::fur::Strand> strands =
      bibo::fur::GenerateStrands(model.RestPositions(), model.colors,
                                 model.fur_triangles, strand_count, 5u);
  REQUIRE(strands.size() == strand_count);
  std::set<unsigned int> roots;
  std::set<int> furry_parts;
  for (const bibo::fur::Strand& strand : strands) {
    roots.insert(strand.vertices[0]);
    furry_parts.insert(model.parts[strand.vertices[0]]);
  }
  CAPTURE(roots.size());
  CHECK(roots.size() > strand_count / 10);
  for (int part = 0; part < part_count; ++part) {
    CAPTURE(part);
    CHECK(furry_parts.count(part) == (bare.count(part) > 0 ? 0u : 1u));
  }
}

/**
 * Lowest point of a part when the animal stands as it is modelled
 */
float Bottom(const FurryModel& model, int part) {
  float bottom = 1e9f;
  std::vector<vec3> positions = model.RestPositions();
  for (std::size_t v = 0; v < positions.size(); ++v) {
    if (model.parts[v] == part) {
      bottom = std::min(bottom, positions[v].y);
    }
  }
  return bottom;
}

Wildlife::Island FlatIsland() {
  Wildlife::Island island;
  island.habitat = [](Wildlife::Kind, vec2) { return true; };
  island.ground = [](vec2, float& height) {
    height = 0.0f;
    return true;
  };
  island.shore = island.ground;
  island.surface = [](vec2) { return 0.0f; };
  return island;
}

int Total() {
  return static_cast<int>(Wildlife::kSquirrelCount + Wildlife::kBadgerCount +
                          Wildlife::kSeagullCount);
}

/**
 * Where the animals that are in the world are
 */
std::vector<vec3> Positions(const Wildlife& wildlife) {
  std::vector<vec3> positions;
  for (const Squirrel& squirrel : wildlife.GetSquirrels()) {
    if (squirrel.IsVisible()) {
      positions.push_back(squirrel.GetPosition());
    }
  }
  for (const Badger& badger : wildlife.GetBadgers()) {
    if (badger.IsVisible()) {
      positions.push_back(badger.GetPosition());
    }
  }
  for (const Seagull& seagull : wildlife.GetSeagulls()) {
    if (seagull.IsVisible()) {
      positions.push_back(seagull.GetPosition());
    }
  }
  return positions;
}
}  // namespace

TEST_CASE(
    "The squirrel and the badger are whole models with fur all over, eyes, a "
    "nose and claws, standing on the ground",
    "[animals][wildlife]") {
  using bibo::scene::kBadgerHeight;
  using bibo::scene::kSquirrelHeight;
  SECTION("The squirrel: red with a white belly, the tail stands up") {
    SquirrelModel model = SquirrelModel::Build();
    CheckFurryModel(model, SquirrelModel::kPartCount, 7000,
                    {SquirrelModel::kEyeLeft, SquirrelModel::kEyeRight,
                     SquirrelModel::kNut});
    for (int leg = 0; leg < SquirrelModel::kLegCount; ++leg) {
      CHECK(std::abs(Bottom(model, SquirrelModel::Paw(leg))) < 0.02f);
    }
    float back = -1e9f, tail_tip = -1e9f, red = 0.0f, other = 0.0f;
    const std::vector<vec3> positions = model.RestPositions();
    for (std::size_t v = 0; v < positions.size(); ++v) {
      if (model.parts[v] == SquirrelModel::kBody ||
          model.parts[v] == SquirrelModel::kChest) {
        back = std::max(back, positions[v].y);
        if (positions[v].y > 0.2f) {
          red += model.colors[v].r;
          other += model.colors[v].g + model.colors[v].b;
        }
      }
      if (model.parts[v] >= SquirrelModel::kTail &&
          model.parts[v] <= SquirrelModel::kTailTip) {
        tail_tip = std::max(tail_tip, positions[v].y);
        // long fur on the tail
        CHECK(model.colors[v].a >= 0.6f - 1e-4f);
      }
    }
    CHECK(back > 0.8f * kSquirrelHeight);
    CHECK(back < 1.1f * kSquirrelHeight);
    CHECK(tail_tip > SquirrelModel::Skeleton().tail[0].y +
                         0.9f * bibo::scene::kSquirrelTailHeight);
    CHECK(red > 1.5f * other);  // a red back
  }
  SECTION("The badger: low and broad, a white head with two black stripes") {
    BadgerModel model = BadgerModel::Build();
    CheckFurryModel(model, BadgerModel::kPartCount, 12000,
                    {BadgerModel::kEyeLeft, BadgerModel::kEyeRight});
    for (int leg = 0; leg < BadgerModel::kLegCount; ++leg) {
      CHECK(std::abs(Bottom(model, BadgerModel::Paw(leg))) < 0.02f);
    }
    float back = -1e9f, width = 0.0f, length = 0.0f;
    int white = 0, black = 0;
    const std::vector<vec3> positions = model.RestPositions();
    for (std::size_t v = 0; v < positions.size(); ++v) {
      vec3 position = positions[v];
      if (model.parts[v] == BadgerModel::kBody ||
          model.parts[v] == BadgerModel::kChest) {
        back = std::max(back, position.y);
        width = std::max(width, std::abs(position.x));
        length = std::max(length, std::abs(position.z));
      }
      // The top of the head: white in the middle, black to both sides of it
      if (model.parts[v] == BadgerModel::kHead &&
          position.y > BadgerModel::Skeleton().neck.y + 0.03f &&
          static_cast<int>(model.surfaces[v]) ==
              bibo::resources::SkinnedModel::kFur) {
        (model.colors[v].r > 0.3f ? white : black)++;
      }
    }
    CHECK(back > 0.9f * kBadgerHeight);
    CHECK(back < 1.1f * kBadgerHeight);
    CHECK(length > 2.0f * width);       // long
    CHECK(2.0f * width > 0.7f * back);  // and broad for its height
    CAPTURE(white, black);
    CHECK(white > 50);
    CHECK(black > 50);
  }
}

TEST_CASE("The seagull is made of parts that fit together", "[animals]") {
  using bibo::scene::BuildCreatureModel;
  using bibo::scene::kSeagullStandHeight;
  auto extent = [](const bibo::world::VegetationMesh& mesh, int axis,
                   float sign) {
    float most = -1e9f;
    for (const bibo::world::VegetationVertex& vertex : mesh.vertices) {
      most = std::max(most, sign * vertex.position[axis]);
    }
    return most;
  };
  // The legs reach the ground under the body
  bibo::world::VegetationMesh leg =
      BuildCreatureModel(CreatureModel::kSeagullLeg);
  CHECK(std::abs(extent(leg, 1, -1.0f) - bibo::scene::kSeagullHip.y -
                 kSeagullStandHeight) < 0.01f);
  // The left wing goes to the left (+x), the right one is its mirror image
  bibo::world::VegetationMesh left =
      BuildCreatureModel(CreatureModel::kSeagullWingInnerLeft);
  bibo::world::VegetationMesh right =
      BuildCreatureModel(CreatureModel::kSeagullWingInnerRight);
  CHECK(extent(left, 0, 1.0f) > bibo::scene::kSeagullWrist.x);
  CHECK(extent(left, 0, -1.0f) < 0.01f);
  CHECK(extent(right, 0, -1.0f) == extent(left, 0, 1.0f));
  REQUIRE(left.vertices.size() == right.vertices.size());
  // The outer wing is longer than the inner one, a wing is thin
  bibo::world::VegetationMesh outer =
      BuildCreatureModel(CreatureModel::kSeagullWingOuterLeft);
  CHECK(extent(outer, 0, 1.0f) > extent(left, 0, 1.0f));
  CHECK(extent(outer, 1, 1.0f) < 0.03f);
}

TEST_CASE(
    "A squirrel hops around its den on the ground it can walk on and sits up "
    "to nibble",
    "[animals][wildlife]") {
  const vec2 den(10.0f, -4.0f);
  Squirrel squirrel(Meadow);
  CHECK_FALSE(squirrel.IsVisible());  // away until it settles
  squirrel.Update(1.0f);
  CHECK_FALSE(squirrel.IsVisible());
  REQUIRE(squirrel.Settle(den, 12u));
  CHECK(squirrel.IsVisible());
  CHECK(squirrel.GetPosition() == vec3(10.0f, 2.0f, -4.0f));
  CHECK(squirrel.GetActivity() == Roamer::Activity::kResting);

  float walked = 0.0f, farthest = 0.0f, most_upright = 0.0f;
  int nibbling = 0, searching = 0;
  vec3 last = squirrel.GetPosition();
  for (int i = 0; i < 90 * 60; ++i) {
    squirrel.Watch(kNobody);
    squirrel.Update(kFrame);
    vec3 position = squirrel.GetPosition();
    walked += glm::distance(position, last);
    last = position;
    farthest = std::max(farthest, glm::distance(Flat(position), den));
    REQUIRE(position.y == 2.0f);
    bool resting = squirrel.GetActivity() == Roamer::Activity::kResting;
    nibbling += squirrel.IsNibbling() ? 1 : 0;
    searching += resting && !squirrel.IsNibbling() ? 1 : 0;
    most_upright = std::max(most_upright, squirrel.GetUpright());
    if (resting && !squirrel.IsNibbling() &&
        squirrel.GetActivityTime() > 1.5f) {
      REQUIRE(squirrel.GetUpright() < 0.1f);  // on all fours
    }
    if (i % 60 == 0) {
      std::vector<glm::mat4> pose = squirrel.GetPose();
      REQUIRE(pose.size() == SquirrelModel::kPartCount);
      for (const glm::mat4& part : pose) {
        REQUIRE(IsFinite(part));
      }
      // The collision sphere is around the body, on the ground
      REQUIRE(squirrel.GetColliderCenter().y - squirrel.GetColliderRadius() >
              1.99f);
    }
  }
  CAPTURE(walked, farthest, nibbling, searching);
  CHECK(walked > 20.0f);
  CHECK(walked < squirrel.GetHabits().walk_speed * 90.0f);  // it pauses
  CHECK(farthest <= squirrel.GetHabits().home_radius + 0.5f);
  // It nibbles upright at some spots and searches the ground at others
  CHECK(nibbling > 60);
  CHECK(searching > 60);
  CHECK(most_upright > 0.95f);

  SECTION("It leaves at once, and is back at its den when it settles again") {
    squirrel.Leave();
    CHECK_FALSE(squirrel.IsVisible());
    REQUIRE(squirrel.Settle(den, 12u));
    CHECK(squirrel.GetPosition() == vec3(10.0f, 2.0f, -4.0f));
  }
  SECTION("It does not settle where it cannot stand") {
    Squirrel other([](vec2 position, float& height) {
      height = 0.0f;
      return position.x > 0.0f;
    });
    CHECK_FALSE(other.Settle(vec2(-5.0f, 0.0f), 3u));
    CHECK_FALSE(other.IsVisible());
    CHECK(other.Settle(vec2(5.0f, 0.0f), 3u));
  }
}

TEST_CASE(
    "A squirrel watches the bear that comes closer and runs away when it comes "
    "too close",
    "[animals][wildlife]") {
  Squirrel squirrel(Meadow);
  REQUIRE(squirrel.Settle(vec2(0.0f), 4u));
  const Roamer::Habits& habits = squirrel.GetHabits();
  // Out of its wary distance nothing happens
  vec3 bear(habits.wary_distance + 8.0f, 3.0f, 0.0f);
  for (int i = 0; i < 60; ++i) {
    squirrel.Watch(bear);
    squirrel.Update(kFrame);
  }
  CHECK(squirrel.GetActivity() != Roamer::Activity::kWatching);
  CHECK(squirrel.GetActivity() != Roamer::Activity::kFleeing);

  // Closer: it sits up, turns to the bear and stays where it is
  vec3 start = squirrel.GetPosition();
  bear = start + vec3(habits.shy_distance + 3.0f, 1.0f, 0.0f);
  for (int i = 0; i < 2 * 60; ++i) {
    squirrel.Watch(bear);
    squirrel.Update(kFrame);
  }
  CHECK(squirrel.GetActivity() == Roamer::Activity::kWatching);
  CHECK(squirrel.GetUpright() > 0.9f);
  CHECK(glm::distance(squirrel.GetPosition(), start) < 0.01f);
  CHECK(glm::dot(squirrel.GetDirection(),
                 glm::normalize(vec3(1.0f, 0.0f, 0.0f))) > 0.95f);

  // Too close: away from the bear, faster than it walks, until it is safe
  bear = squirrel.GetPosition() + vec3(habits.shy_distance - 2.0f, 1.0f, 0.0f);
  squirrel.Watch(bear);
  squirrel.Update(kFrame);
  CHECK(squirrel.GetActivity() == Roamer::Activity::kFleeing);
  float fastest = 0.0f;
  vec3 last = squirrel.GetPosition();
  for (int i = 0; i < 5 * 60; ++i) {
    squirrel.Watch(bear);
    squirrel.Update(kFrame);
    fastest =
        std::max(fastest, glm::distance(squirrel.GetPosition(), last) / kFrame);
    last = squirrel.GetPosition();
  }
  CAPTURE(fastest);
  CHECK(fastest > 2.0f * habits.walk_speed);
  CHECK(fastest <= habits.flee_speed + 1e-3f);
  CHECK(glm::distance(Flat(squirrel.GetPosition()), Flat(bear)) >
        habits.safe_distance - 0.5f);
  CHECK(squirrel.GetActivity() == Roamer::Activity::kWatching);  // from afar
  CHECK(squirrel.GetUpright() > 0.9f);

  // The bear goes away: it goes on with what it does, and back to its den
  for (int i = 0; i < 60 * 60; ++i) {
    squirrel.Watch(kNobody);
    squirrel.Update(kFrame);
  }
  CHECK(squirrel.GetActivity() != Roamer::Activity::kWatching);
  CHECK(glm::distance(Flat(squirrel.GetPosition()), vec2(0.0f)) <
        1.5f * habits.home_radius + 0.5f);
}

TEST_CASE(
    "A wild animal does not go into the water, up a steep bank or through a "
    "tree, also when it runs away",
    "[animals][wildlife]") {
  // A meadow between the water (x < -6), a bank that is too steep (x > 6) and
  // a row of trees (z > 6)
  Roamer::Ground ground = [](vec2 position, float& height) {
    height = position.x > 6.0f ? 5.0f : 0.0f;
    return position.x > -6.0f;
  };
  Roamer::Path path = [](vec3 from, vec3 to) {
    return from.z < 6.0f && to.z < 6.0f;
  };
  Squirrel squirrel(ground, path);
  Badger badger(ground, path);
  REQUIRE(squirrel.Settle(vec2(0.0f), 21u));
  REQUIRE(badger.Settle(vec2(1.0f, -2.0f), 22u));
  // The bear walks up and down the meadow and chases them
  for (int i = 0; i < 120 * 60; ++i) {
    float t = static_cast<float>(i) * kFrame;
    vec3 bear(5.0f * std::sin(0.31f * t), 1.0f,
              -12.0f + 16.0f * std::sin(0.11f * t));
    for (Roamer* animal :
         {static_cast<Roamer*>(&squirrel), static_cast<Roamer*>(&badger)}) {
      animal->Watch(bear);
      animal->Update(kFrame);
      vec3 position = animal->GetPosition();
      REQUIRE(position.x > -6.0f);
      REQUIRE(position.x <= 6.0f);  // not up the bank
      // not through the trees (it turns in a small arc)
      REQUIRE(position.z < 7.2f);
    }
  }
}

TEST_CASE(
    "A badger trundles around its sett and digs, it trots away from the bear "
    "more slowly than a squirrel",
    "[animals][wildlife]") {
  const vec2 sett(-20.0f, 30.0f);
  Badger badger(Meadow);
  REQUIRE(badger.Settle(sett, 77u));
  float walked = 0.0f, farthest = 0.0f;
  int digging = 0;
  vec3 last = badger.GetPosition();
  for (int i = 0; i < 90 * 60; ++i) {
    badger.Watch(kNobody);
    badger.Update(kFrame);
    walked += glm::distance(badger.GetPosition(), last);
    last = badger.GetPosition();
    farthest = std::max(farthest, glm::distance(Flat(last), sett));
    digging += badger.IsDigging() ? 1 : 0;
    if (i % 60 == 0) {
      std::vector<glm::mat4> pose = badger.GetPose();
      REQUIRE(pose.size() == BadgerModel::kPartCount);
      for (const glm::mat4& part : pose) {
        REQUIRE(IsFinite(part));
      }
    }
  }
  CAPTURE(walked, farthest, digging);
  CHECK(walked > 10.0f);
  CHECK(walked < badger.GetHabits().walk_speed * 90.0f);
  CHECK(farthest <= badger.GetHabits().home_radius + 0.5f);
  CHECK(digging > 10 * 60);

  // While it digs its head is down in the hole, it comes up to look at the
  // bear
  auto head_height = [&]() {
    return vec3(badger.GetPose()[BadgerModel::kHead] *
                glm::vec4(0.0f, 0.0f, 0.15f, 1.0f))
        .y;
  };
  for (int i = 0;
       i < 60 * 60 && !(badger.IsDigging() && badger.GetActivityTime() > 1.5f);
       ++i) {
    badger.Update(kFrame);
  }
  REQUIRE(badger.IsDigging());
  float digging_head = head_height();
  const Roamer::Habits& habits = badger.GetHabits();
  vec3 bear =
      badger.GetPosition() + vec3(0.0f, 1.5f, habits.shy_distance + 3.0f);
  for (int i = 0; i < 2 * 60; ++i) {
    badger.Watch(bear);
    badger.Update(kFrame);
  }
  CHECK(badger.GetActivity() == Roamer::Activity::kWatching);
  CHECK(head_height() > digging_head + 0.1f);

  bear = badger.GetPosition() + vec3(0.0f, 1.5f, habits.shy_distance - 1.0f);
  float fastest = 0.0f;
  last = badger.GetPosition();
  for (int i = 0; i < 4 * 60; ++i) {
    badger.Watch(bear);
    badger.Update(kFrame);
    fastest =
        std::max(fastest, glm::distance(badger.GetPosition(), last) / kFrame);
    last = badger.GetPosition();
  }
  CHECK(glm::distance(Flat(last), Flat(bear)) > habits.shy_distance);
  CHECK(fastest > habits.walk_speed);
  CHECK(fastest < Squirrel::MakeHabits().flee_speed);
}

TEST_CASE(
    "A seagull stands at its spot, flies off when the bear comes close, "
    "circles above it and lands again when the bear is gone",
    "[animals][wildlife]") {
  Seagull::Ground shore = [](vec2 position, float& height) {
    height = 1.0f;
    return std::abs(position.x) < 30.0f;
  };
  // The land around its spot, a hill to the north
  Seagull::Surface surface = [](vec2 position) {
    return position.y > 8.0f ? 6.0f : 1.0f;
  };
  const vec2 spot(2.0f, 3.0f);
  const float stand = 1.0f + bibo::scene::kSeagullStandHeight * Seagull::kScale;
  Seagull gull(shore, surface);
  CHECK_FALSE(gull.IsVisible());
  CHECK(gull.GetParts().empty());
  CHECK_FALSE(gull.Settle(vec2(40.0f, 0.0f), 7u));  // no shore there
  REQUIRE(gull.Settle(spot, 7u));
  REQUIRE(gull.GetActivity() == Seagull::Activity::kStanding);
  CHECK(gull.GetPosition() == vec3(2.0f, stand, 3.0f));
  // On the ground: the body, the head, the beak, the legs and the folded wings
  CHECK(gull.GetParts().size() == 6);

  // It walks a few steps around its spot
  bool walked = false;
  for (int i = 0; i < 9 * 60; ++i) {
    gull.Watch(kNobody);
    gull.Update(kFrame);
    walked = walked || gull.GetActivity() == Seagull::Activity::kWalking;
    REQUIRE_FALSE(gull.IsAirborne());
    REQUIRE(glm::distance(Flat(gull.GetPosition()), spot) < 3.0f);
    REQUIRE(gull.GetPosition().y == stand);
  }
  CHECK(walked);

  // The bear comes: up and away from it
  vec3 bear =
      gull.GetPosition() + vec3(Seagull::kShyDistance - 3.0f, 0.5f, 0.0f);
  gull.Watch(bear);
  gull.Update(kFrame);
  REQUIRE(gull.GetActivity() == Seagull::Activity::kTakingOff);
  CHECK(gull.GetDirection().x < -0.9f);
  // In the air: the two parts of each wing instead of the folded wings
  CHECK(gull.GetParts().size() == 9);
  float highest = 0.0f, farthest = 0.0f, most_flapping = 0.0f,
        least_flapping = 1.0f;
  for (int i = 0; i < 70 * 60; ++i) {
    gull.Watch(bear);
    gull.Update(kFrame);
    vec3 position = gull.GetPosition();
    REQUIRE(gull.IsAirborne());  // it does not land next to the bear
    highest = std::max(highest, position.y);
    farthest = std::max(farthest, glm::distance(Flat(position), spot));
    if (gull.GetActivity() == Seagull::Activity::kFlying) {
      // Above the land, also above the hill
      REQUIRE(position.y > surface(Flat(position)) + 2.0f);
      most_flapping = std::max(most_flapping, gull.GetFlapping());
      least_flapping = std::min(least_flapping, gull.GetFlapping());
    }
    for (const Seagull::Part& part : gull.GetParts()) {
      REQUIRE(
          std::isfinite(part.position.x + part.position.y + part.position.z));
      REQUIRE(std::abs(glm::length(part.rotation) - 1.0f) < 1e-3f);
    }
  }
  CAPTURE(highest, farthest);
  CHECK(gull.GetActivity() == Seagull::Activity::kFlying);
  CHECK(highest > 1.0f + Seagull::kMinAltitude - 1.0f);
  CHECK(highest < 6.0f + Seagull::kMaxAltitude + 3.0f);
  CHECK(farthest < 24.0f);  // around its spot
  // It glides and beats its wings in turns
  CHECK(most_flapping > 0.9f);
  CHECK(least_flapping < 0.1f);

  // The bear is gone: it comes down to its spot
  int frames = 0;
  for (; frames < 60 * 60 && gull.IsAirborne(); ++frames) {
    gull.Watch(kNobody);
    gull.Update(kFrame);
    REQUIRE(gull.GetPosition().y >= stand - 1e-3f);  // not into the ground
  }
  CAPTURE(frames);
  REQUIRE(gull.GetActivity() == Seagull::Activity::kStanding);
  CHECK(gull.GetPosition() == vec3(2.0f, stand, 3.0f));
  CHECK(gull.GetParts().size() == 6);

  SECTION("After a while it flies off by itself") {
    bool flew = false;
    for (int i = 0; i < 40 * 60 && !flew; ++i) {
      gull.Watch(kNobody);
      gull.Update(kFrame);
      flew = gull.IsAirborne();
    }
    CHECK(flew);
  }
  SECTION("With steps of a tenth of a second it lands as well") {
    gull.Watch(gull.GetPosition() + vec3(1.0f, 0.0f, 0.0f));
    gull.Update(0.1f);
    REQUIRE(gull.IsAirborne());
    for (int i = 0; i < 10 * 120 && gull.IsAirborne(); ++i) {
      gull.Watch(kNobody);
      gull.Update(0.1f);
    }
    CHECK(gull.GetActivity() == Seagull::Activity::kStanding);
  }
  SECTION("Some gulls are in the air when they come") {
    Seagull other(shore, surface);
    REQUIRE(other.Settle(spot, 9u));
    CHECK(other.GetActivity() == Seagull::Activity::kFlying);
    CHECK(other.GetPosition().y > 1.0f + Seagull::kMinAltitude - 0.01f);
  }
}

TEST_CASE("The dens of the island are the same every time", "[wildlife]") {
  // Squirrels only live in the east
  Wildlife::Island island = FlatIsland();
  island.habitat = [](Wildlife::Kind kind, vec2 position) {
    return kind != Wildlife::Kind::kSquirrel || position.x > 0.0f;
  };
  Wildlife wildlife(island);
  int counts[Wildlife::kKindCount] = {};
  std::set<std::uint32_t> ids;
  int dens = 0;
  for (int z = -6; z < 6; ++z) {
    for (int x = -6; x < 6; ++x) {
      std::vector<Wildlife::Den> cell = wildlife.DensOfCell(x, z);
      std::vector<Wildlife::Den> again = wildlife.DensOfCell(x, z);
      REQUIRE(cell.size() == again.size());
      for (std::size_t i = 0; i < cell.size(); ++i) {
        const Wildlife::Den& den = cell[i];
        REQUIRE(den.position == again[i].position);
        REQUIRE(den.id == again[i].id);
        REQUIRE(den.id != 0u);
        ids.insert(den.id);
        ++dens;
        counts[static_cast<int>(den.kind)]++;
        // In its cell, where its kind can live
        REQUIRE(den.position.x >= static_cast<float>(x) * Wildlife::kCellSize);
        REQUIRE(den.position.x <=
                static_cast<float>(x + 1) * Wildlife::kCellSize);
        REQUIRE(den.position.y >= static_cast<float>(z) * Wildlife::kCellSize);
        REQUIRE(den.position.y <=
                static_cast<float>(z + 1) * Wildlife::kCellSize);
        if (den.kind == Wildlife::Kind::kSquirrel) {
          REQUIRE(den.position.x > 0.0f);
        }
      }
    }
  }
  CAPTURE(counts[0], counts[1], counts[2]);
  CHECK(static_cast<int>(ids.size()) == dens);  // every den is its own
  // More squirrels than badgers per cell, gulls in groups
  CHECK(counts[0] > 72);  // of 72 cells in the east
  CHECK(counts[1] > 40);
  CHECK(counts[1] < 144);
  CHECK(counts[2] > 2 * 144);

  // Around a point: the closest first
  const vec2 center(30.0f, -20.0f);
  std::vector<Wildlife::Den> around = wildlife.FindDens(center, 50.0f);
  REQUIRE(around.size() > 10);
  for (std::size_t i = 0; i < around.size(); ++i) {
    REQUIRE(glm::distance(around[i].position, center) <= 50.0f);
    if (i > 0) {
      REQUIRE(glm::distance(around[i].position, center) >=
              glm::distance(around[i - 1].position, center));
    }
  }
}

TEST_CASE(
    "The wild animals live around the bear: the ones it leaves behind move to "
    "the dens where it goes",
    "[wildlife]") {
  Wildlife wildlife(FlatIsland());
  CHECK(wildlife.GetPresentCount() == 0);
  vec3 bear(10.0f, 0.0f, 5.0f);
  wildlife.Update(kFrame, bear, bear);
  // At the start they are all there, close to the bear
  REQUIRE(wildlife.GetPresentCount() == Total());
  std::vector<vec3> first = Positions(wildlife);
  for (const vec3& position : first) {
    REQUIRE(glm::distance(Flat(position), Flat(bear)) <=
            Wildlife::kSettleRadius + 15.0f);
  }
  // Everyone at its own den
  std::set<std::pair<float, float>> dens;
  for (const Squirrel& squirrel : wildlife.GetSquirrels()) {
    dens.insert({squirrel.GetDen().x, squirrel.GetDen().y});
  }
  CHECK(dens.size() == Wildlife::kSquirrelCount);

  SECTION("They stay while the bear is around") {
    for (int i = 0; i < 10 * 60; ++i) {
      // The bear walks around a bit
      vec3 there = bear + vec3(20.0f * std::sin(0.01f * static_cast<float>(i)),
                               0.0f, 0.0f);
      wildlife.Update(kFrame, there, there);
      REQUIRE(wildlife.GetPresentCount() == Total());
    }
    for (const Squirrel& squirrel : wildlife.GetSquirrels()) {
      CHECK(dens.contains({squirrel.GetDen().x, squirrel.GetDen().y}));
    }
  }
  SECTION("The bear goes far away: they are where it is now, not too close") {
    vec3 there = bear + vec3(400.0f, 0.0f, -300.0f);
    for (int i = 0; i < 40; ++i) {
      wildlife.Update(kFrame, there, there);
    }
    REQUIRE(wildlife.GetPresentCount() == Total());
    for (const vec3& position : Positions(wildlife)) {
      REQUIRE(glm::distance(Flat(position), Flat(there)) <=
              Wildlife::kSettleRadius + 15.0f);
    }
    // (an animal that appeared next to the bear would run away at once)
    for (const Squirrel& squirrel : wildlife.GetSquirrels()) {
      CHECK(glm::distance(squirrel.GetDen(), Flat(there)) >=
            Wildlife::kMinSettleDistance);
    }
    for (const Seagull& seagull : wildlife.GetSeagulls()) {
      CHECK(glm::distance(Flat(seagull.GetSpot()), Flat(there)) >=
            Wildlife::kMinSettleDistance);
    }
  }
  SECTION("None comes or goes where the camera would notice it") {
    std::vector<vec2> before;
    for (const Squirrel& squirrel : wildlife.GetSquirrels()) {
      before.push_back(squirrel.GetDen());
    }
    // The bear is far ahead, the camera looks at everything from behind it
    Wildlife::Viewer viewer;
    viewer.sees = [](vec3) { return true; };
    viewer.position = bear + vec3(55.0f, 0.0f, 0.0f);
    vec3 there = bear + vec3(Wildlife::kLeaveRadius + 40.0f, 0.0f, 0.0f);
    for (int i = 0; i < 40; ++i) {
      wildlife.Update(kFrame, there, there, viewer);
    }
    // The ones close to the camera are still where they were, the others left,
    // and the ones that came appeared far from it
    int stayed = 0, moved = 0;
    for (std::size_t i = 0; i < before.size(); ++i) {
      const Squirrel& squirrel = wildlife.GetSquirrels()[i];
      float was = glm::distance(before[i], Flat(viewer.position));
      CAPTURE(i, was);
      if (squirrel.IsVisible() && squirrel.GetDen() == before[i]) {
        ++stayed;
        CHECK(was < Wildlife::kNoticeDistance + 8.0f);
      } else {
        ++moved;
        CHECK(was > Wildlife::kNoticeDistance - 8.0f);
        if (squirrel.IsVisible()) {
          CHECK(glm::distance(squirrel.GetDen(), Flat(viewer.position)) >=
                Wildlife::kNoticeDistance);
        }
      }
    }
    CAPTURE(stayed, moved);
    CHECK(stayed > 0);
    CHECK(moved > 0);
  }
  SECTION("Reset: all away, then around the bear as at the start") {
    for (int i = 0; i < 5 * 60; ++i) {
      wildlife.Update(kFrame, bear, bear);
    }
    wildlife.Reset();
    CHECK(wildlife.GetPresentCount() == 0);
    for (const Squirrel& squirrel : wildlife.GetSquirrels()) {
      CHECK_FALSE(squirrel.IsVisible());
    }
    wildlife.Update(kFrame, bear, bear);
    REQUIRE(wildlife.GetPresentCount() == Total());
    std::vector<vec3> again = Positions(wildlife);
    REQUIRE(again.size() == first.size());
    for (std::size_t i = 0; i < first.size(); ++i) {
      CHECK(glm::distance(again[i], first[i]) < 0.5f);
    }
  }
}

TEST_CASE(
    "Wild animals far from the bear that nobody sees are only updated every "
    "few frames, with the time that passed",
    "[wildlife]") {
  // The animals live in a ring around the bear, out of its near distance
  const float ring = Wildlife::kNearDistance + 18.0f;
  Wildlife::Island island = FlatIsland();
  island.habitat = [ring](Wildlife::Kind, vec2 position) {
    return glm::length(position) > ring;
  };
  const vec3 bear(0.0f);
  const int frames = 24;  // less than a squirrel rests at its first spot

  SECTION("Nobody looks: in turns") {
    Wildlife wildlife(island);
    wildlife.Update(kFrame, bear, bear);
    const int present = wildlife.GetPresentCount();
    REQUIRE(present == Total());
    int updates = wildlife.GetUpdatedCount();
    for (int i = 1; i < frames; ++i) {
      wildlife.Update(kFrame, bear, bear);
      CHECK(wildlife.GetUpdatedCount() < present);
      updates += wildlife.GetUpdatedCount();
    }
    // Every animal once in kFarInterval frames
    CHECK(updates == present * frames / Wildlife::kFarInterval);
    // The same time passed for them (but for the frames since their last turn)
    for (const Squirrel& squirrel : wildlife.GetSquirrels()) {
      REQUIRE(squirrel.GetActivity() == Roamer::Activity::kResting);
      CHECK(squirrel.GetActivityTime() <=
            static_cast<float>(frames) * kFrame + 1e-4f);
      CHECK(squirrel.GetActivityTime() >=
            static_cast<float>(frames - Wildlife::kFarInterval) * kFrame);
    }
  }
  SECTION("The camera sees them: in every frame") {
    Wildlife::Viewer viewer;
    viewer.position = bear;
    viewer.sees = [](vec3) { return true; };
    Wildlife wildlife(island);
    for (int i = 0; i < frames; ++i) {
      wildlife.Update(kFrame, bear, bear, viewer);
      REQUIRE(wildlife.GetUpdatedCount() == Total());
    }
    for (const Squirrel& squirrel : wildlife.GetSquirrels()) {
      CHECK(std::abs(squirrel.GetActivityTime() -
                     static_cast<float>(frames) * kFrame) < 1e-4f);
    }
  }
  SECTION("Close to the bear: in every frame") {
    Wildlife wildlife(FlatIsland());
    for (int i = 0; i < frames; ++i) {
      wildlife.Update(kFrame, bear, bear);
      REQUIRE(wildlife.GetUpdatedCount() == Total());
    }
  }
}

TEST_CASE("A running bear scares animals from further away than a walking one",
          "[animals][wildlife]") {
  // How close the bear gets before the squirrel runs away
  auto distance_at = [](float speed) {
    Squirrel squirrel(Meadow);
    REQUIRE(squirrel.Settle(vec2(0.0f), 31u));
    for (float x = 30.0f; x > 0.0f; x -= speed * kFrame) {
      squirrel.Watch(squirrel.GetPosition() + vec3(x, 1.0f, 0.0f));
      squirrel.Update(kFrame);
      if (squirrel.GetActivity() == Roamer::Activity::kFleeing) {
        return x;
      }
    }
    return 0.0f;
  };
  const float walking = distance_at(2.0f), running = distance_at(10.0f);
  CAPTURE(walking, running);
  CHECK(walking > 2.0f);
  CHECK(running > 1.15f * walking);
}

TEST_CASE("A squirrel gets used to a bear that keeps calm",
          "[animals][wildlife]") {
  Squirrel squirrel(Meadow);
  REQUIRE(squirrel.Settle(vec2(0.0f), 8u));
  const float shy = squirrel.GetShyDistance();
  const vec3 bear = squirrel.GetPosition() +
                    vec3(squirrel.GetHabits().shy_distance + 3.0f, 1.0f, 0.0f);
  bool fled = false;
  int busy = 0;
  for (int i = 0; i < 60 * 60; ++i) {
    squirrel.Watch(bear);
    squirrel.Update(kFrame);
    fled = fled || squirrel.GetActivity() == Roamer::Activity::kFleeing;
    busy +=
        i > 45 * 60 && (squirrel.GetActivity() == Roamer::Activity::kResting ||
                        squirrel.GetActivity() == Roamer::Activity::kWalking)
            ? 1
            : 0;
  }
  CHECK_FALSE(fled);
  CHECK(squirrel.GetTrust() > 0.8f);
  CHECK(squirrel.GetShyDistance() < 0.9f * shy);
  CHECK(busy > 5 * 60);  // it goes on with what it does
  // The bear runs: the trust is gone soon
  for (int i = 0; i < 6 * 60; ++i) {
    float t = static_cast<float>(i) * kFrame;
    squirrel.Watch(squirrel.GetPosition() +
                   vec3(12.0f * std::cos(t), 1.0f, 12.0f * std::sin(t)));
    squirrel.Update(kFrame);
  }
  CHECK(squirrel.GetTrust() < 0.5f);
}

TEST_CASE("A squirrel runs up a tree and comes down when the bear is gone",
          "[animals][wildlife]") {
  const bibo::scene::Trunk tree{vec3(-4.0f, 2.0f, 1.0f), 0.3f, 3.4f};
  Squirrel squirrel(Meadow, nullptr,
                    [&tree](vec3, vec3, bibo::scene::Trunk& trunk) {
                      trunk = tree;
                      return true;
                    });
  REQUIRE(squirrel.Settle(vec2(0.0f), 6u));
  const vec3 bear(4.0f, 3.0f, 0.0f);
  float highest = 0.0f, largest_step = 0.0f;
  vec3 last = squirrel.GetPosition();
  int climbing = 0;
  for (int i = 0; i < 12 * 60; ++i) {
    squirrel.Watch(bear);
    squirrel.Update(kFrame);
    climbing += squirrel.GetActivity() == Roamer::Activity::kClimbing ? 1 : 0;
    // Where it is drawn: no jumps
    vec3 body(squirrel.GetPose()[SquirrelModel::kBody][3]);
    if (i > 0) {
      largest_step = std::max(largest_step, glm::distance(body, last));
    }
    last = body;
    highest = std::max(highest, squirrel.GetPosition().y);
  }
  CAPTURE(highest, largest_step);
  CHECK(climbing > 6 * 60);
  CHECK(highest > 2.0f + 2.0f);
  CHECK(largest_step < 0.35f);
  // It clings to the side away from the bear
  CHECK(squirrel.GetPosition().x < tree.base.x);
  for (int i = 0; i < 20 * 60; ++i) {
    squirrel.Watch(kNobody);
    squirrel.Update(kFrame);
  }
  CHECK(squirrel.GetActivity() != Roamer::Activity::kClimbing);
  CHECK(std::abs(squirrel.GetPosition().y - 2.0f) < 1e-3f);
}

TEST_CASE("A frightened animal warns the others of its kind around it",
          "[animals][wildlife]") {
  SECTION("A squirrel stops and looks where the bear is") {
    Squirrel squirrel(Meadow);
    REQUIRE(squirrel.Settle(vec2(0.0f), 14u));
    CHECK_FALSE(squirrel.TakeAlarm());
    squirrel.Watch(kNobody);
    squirrel.Alarm(vec3(20.0f, 2.0f, 0.0f));
    int watching = 0;
    for (int i = 0; i < 10 * 60; ++i) {
      squirrel.Update(kFrame);
      watching += squirrel.GetActivity() == Roamer::Activity::kWatching ? 1 : 0;
      if (i == 2 * 60) {
        CHECK(squirrel.GetDirection().x > 0.9f);
      }
    }
    CHECK(watching > 2 * 60);
    CHECK(watching < 6 * 60);  // nothing comes: it goes on
    CHECK_FALSE(squirrel.TakeAlarm());
    squirrel.Watch(squirrel.GetPosition() + vec3(1.0f, 0.0f, 0.0f));
    squirrel.Update(kFrame);
    CHECK(squirrel.TakeAlarm());
    CHECK_FALSE(squirrel.TakeAlarm());  // once
  }
  SECTION("The gulls take off together, not the ones further away") {
    // Gulls close to each other and at another place
    Wildlife::Island island = FlatIsland();
    island.habitat = [](Wildlife::Kind kind, vec2 position) {
      return kind == Wildlife::Kind::kSeagull &&
             (glm::distance(position, vec2(30.0f, 0.0f)) < 14.0f ||
              glm::distance(position, vec2(-40.0f, 0.0f)) < 14.0f);
    };
    Wildlife wildlife(island);
    auto update = [&](vec3 bear, int frames) {
      for (int i = 0; i < frames; ++i) {
        wildlife.Update(kFrame, bear, bear);
      }
    };
    const vec3 start(0.0f, 1.0f, 40.0f);
    update(start, 1);
    // A gull that stands with another one next to it, out of reach of the bear
    // that comes from the other side
    const std::vector<Seagull>& gulls = wildlife.GetSeagulls();
    int first = -1, second = -1;
    vec3 bear(0.0f);
    for (std::size_t a = 0; a < gulls.size(); ++a) {
      for (std::size_t b = 0; b < gulls.size(); ++b) {
        vec2 gap = Flat(gulls[b].GetPosition() - gulls[a].GetPosition());
        if (a == b || first >= 0 || !gulls[a].IsVisible() ||
            !gulls[b].IsVisible() || gulls[a].IsAirborne() ||
            gulls[b].IsAirborne() || glm::length(gap) < 3.0f ||
            glm::length(gap) > Wildlife::kFlockDistance) {
          continue;
        }
        first = static_cast<int>(a);
        second = static_cast<int>(b);
        vec2 out = -glm::normalize(gap) * (Seagull::kShyDistance - 0.5f);
        bear = gulls[a].GetPosition() + vec3(out.x, 1.0f, out.y);
      }
    }
    REQUIRE(first >= 0);
    REQUIRE(glm::distance(Flat(gulls[second].GetPosition()), Flat(bear)) >
            Seagull::kShyDistance);
    std::vector<std::size_t> others;
    for (std::size_t i = 0; i < gulls.size(); ++i) {
      if (gulls[i].IsVisible() && !gulls[i].IsAirborne() &&
          glm::distance(Flat(gulls[i].GetPosition()), Flat(bear)) > 40.0f) {
        others.push_back(i);
      }
    }
    REQUIRE_FALSE(others.empty());
    update(bear, 2);
    CHECK(gulls[first].IsAirborne());
    CHECK_FALSE(gulls[second].IsAirborne());  // it needs a moment
    update(bear, 60);
    CHECK(gulls[second].IsAirborne());
    for (std::size_t i : others) {
      CHECK_FALSE(gulls[i].IsAirborne());
    }
  }
}

TEST_CASE("A squirrel holds a nut in its paws while it nibbles",
          "[animals][wildlife]") {
  Squirrel squirrel(Meadow);
  REQUIRE(squirrel.Settle(vec2(0.0f), 12u));
  int with_nut = 0, without = 0;
  for (int i = 0; i < 90 * 60; ++i) {
    squirrel.Watch(kNobody);
    squirrel.Update(kFrame);
    without += squirrel.HasNut() ? 0 : 1;
    if (squirrel.HasNut() && squirrel.GetUpright() > 0.95f && i % 10 == 0) {
      ++with_nut;
      std::vector<glm::mat4> pose = squirrel.GetPose();
      const vec3 nut(pose[SquirrelModel::kNut][3]);
      for (int paw :
           {SquirrelModel::kFrontLeftPaw, SquirrelModel::kFrontRightPaw}) {
        REQUIRE(glm::distance(vec3(pose[paw][3]), nut) <
                0.12f * Squirrel::kScale);
      }
    }
  }
  CHECK(with_nut > 10);
  CHECK(without > 60);
}

TEST_CASE("A badger throws up earth when it digs and scratches itself",
          "[animals][wildlife]") {
  Badger badger(Meadow);
  REQUIRE(badger.Settle(vec2(0.0f), 77u));
  std::size_t most = 0;
  int scratching = 0;
  for (int i = 0; i < 120 * 60; ++i) {
    badger.Watch(kNobody);
    badger.Update(kFrame);
    scratching += badger.IsScratching() ? 1 : 0;
    std::vector<Badger::Clod> clods = badger.GetClods();
    REQUIRE((clods.empty() || badger.IsDigging()));
    most = std::max(most, clods.size());
    for (const Badger::Clod& clod : clods) {
      REQUIRE(clod.size > 0.0f);
      REQUIRE(clod.position.y > 2.0f - 0.05f);  // not under the ground
      REQUIRE(glm::distance(clod.position, badger.GetPosition()) < 2.0f);
    }
  }
  CHECK(most >= 4);
  CHECK(scratching > 30);
}

TEST_CASE("A seagull steps, pecks, preens and calls, and looks at the bear",
          "[animals][wildlife]") {
  using Act = Seagull::Act;
  Seagull::Ground shore = [](vec2, float& height) {
    height = 1.0f;
    return true;
  };
  Seagull gull(shore, [](vec2) { return 1.0f; });
  std::set<Act> acts;
  int steps = 0;
  // The parts: the body, the head, the beak and the legs
  for (std::uint32_t seed : {7u, 10u, 13u, 16u}) {
    REQUIRE(gull.Settle(vec2(0.0f), seed));
    float lifted = 0.0f;
    for (int i = 0; i < 40 * 60 && !gull.IsAirborne(); ++i) {
      gull.Watch(kNobody);
      gull.Update(kFrame);
      if (gull.IsAirborne()) {
        break;
      }
      acts.insert(gull.GetAct());
      std::vector<Seagull::Part> parts = gull.GetParts();
      REQUIRE(parts.size() == 6);
      REQUIRE(parts[3].model == CreatureModel::kSeagullLeg);
      REQUIRE(parts[4].model == CreatureModel::kSeagullLeg);
      // At least one foot is on the ground, none is in it
      float lowest = 1e9f, highest = -1e9f;
      for (int leg = 3; leg <= 4; ++leg) {
        const float length =
            bibo::scene::kSeagullStandHeight + bibo::scene::kSeagullHip.y;
        float foot =
            (parts[leg].position +
             parts[leg].rotation * vec3(0.0f, -length * parts[leg].scale, 0.0f))
                .y;
        lowest = std::min(lowest, foot);
        highest = std::max(highest, foot);
      }
      REQUIRE(std::abs(lowest - 1.0f) < 0.02f);
      if (highest > 1.02f && lifted <= 1.02f) {
        ++steps;
      }
      lifted = highest;
    }
  }
  CHECK(steps > 6);
  CHECK(acts == std::set<Act>{Act::kLook, Act::kPeck, Act::kPreen, Act::kCall});

  // The bear comes closer, from the side: the head turns to it, the gull stays
  REQUIRE(gull.Settle(vec2(0.0f), 7u));
  const vec3 bear =
      gull.GetPosition() + vec3(Seagull::kShyDistance + 4.0f, 0.5f, 0.0f);
  const float neck = gull.GetParts()[1].position.y;
  for (int i = 0; i < 60; ++i) {
    gull.Watch(bear);
    gull.Update(kFrame);
  }
  REQUIRE_FALSE(gull.IsAirborne());
  const Seagull::Part head = gull.GetParts()[1];
  CHECK((head.rotation * vec3(0.0f, 0.0f, 1.0f)).x > 0.6f);
  CHECK(head.position.y > neck + 0.02f);  // it stretches its neck
}
