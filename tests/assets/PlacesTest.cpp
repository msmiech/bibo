#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <vector>

#include "Scene/Achievements.hpp"
#include "Scene/BearCharacter.hpp"
#include "Scene/Honeycombs.hpp"
#include "Scene/OpenSea.hpp"
#include "Scene/Places.hpp"
#include "TestSupport.hpp"
#include "Util/Math.hpp"
#include "World/Landmarks.hpp"
#include "World/WorldGenerator.hpp"

using bibo::math::Flat;
using bibo::scene::Achievements;
using bibo::scene::Honeycombs;
using bibo::scene::OpenSea;
using bibo::test::SharedWorldGenerator;
using glm::vec2;
using glm::vec3;

namespace places = bibo::scene::places;

TEST_CASE("There is a place for every honeycomb that the bear can reach",
          "[assets][world][honeycombs]") {
  const bibo::world::WorldGenerator& world = SharedWorldGenerator();
  const std::vector<vec3> spots = places::FindHoneycombs(world);
  REQUIRE(spots.size() == static_cast<std::size_t>(Honeycombs::kCount));
  CHECK(places::FindHoneycombs(world) == spots);  // the same every time
  int high = 0;
  for (std::size_t i = 0; i < spots.size(); ++i) {
    CAPTURE(i, spots[i]);
    CHECK(places::IsWalkable(world, Flat(spots[i])));
    // How high its middle is above the middle of a standing bear: a jump brings
    // the bear well within its reach
    const float height = spots[i].y - world.Height(Flat(spots[i])) -
                         bibo::scene::BearCharacter::GroundOffset();
    CHECK(height <
          bibo::scene::BearCharacter::kJumpHeight + 0.5f * Honeycombs::kReach);
    high += height > Honeycombs::kReach + 0.2f ? 1 : 0;
    for (std::size_t j = 0; j < i; ++j) {
      CHECK(glm::distance(Flat(spots[i]), Flat(spots[j])) > 15.0f);
    }
  }
  CHECK(high >= 1);  // some of them take a jump
}

TEST_CASE("The ice floes drift in deep water off the coast",
          "[assets][world][sea]") {
  const bibo::world::WorldGenerator& world = SharedWorldGenerator();
  const std::vector<places::Floe> floes =
      places::FindFloes(world, OpenSea::kFloeCount);
  REQUIRE(floes.size() == static_cast<std::size_t>(OpenSea::kFloeCount));
  auto shore = [&world](const places::Floe& floe) {
    float away = 0.0f;
    while (away < 500.0f &&
           world.Height(Flat(floe.center) + floe.to_coast * away) <
               world.GetSeaLevel()) {
      away += 1.0f;
    }
    return away;
  };
  for (const places::Floe& floe : floes) {
    CAPTURE(floe.center, floe.radius);
    CHECK(world.Height(Flat(floe.center)) < world.GetSeaLevel() - 3.0f);
    CHECK(shore(floe) < 120.0f);  // the bear can swim there
    CHECK(shore(floe) > floe.radius + 5.0f);
    CHECK(shore(floe) <= shore(floes.back()));
  }
}

TEST_CASE("There are enough places for the explorer",
          "[assets][world][achievements]") {
  const std::size_t points =
      SharedWorldGenerator().GetLandmarks().GetPointsOfInterest().size();
  for (const Achievements::Definition& definition :
       Achievements::GetDefinitions()) {
    if (definition.statistic == bibo::scene::Statistic::kPlaces) {
      CHECK(definition.goal <= static_cast<float>(points));
    }
  }
}

TEST_CASE("The ground hides what is behind a hill", "[assets][world]") {
  const bibo::world::WorldGenerator& world = SharedWorldGenerator();
  const vec2 middle = world.GetCenter();
  const vec3 high(middle.x, 500.0f, middle.y);
  CHECK(places::HasSight(world, high, high + vec3(80.0f, 0.0f, 0.0f)));
  CHECK_FALSE(
      places::HasSight(world, high, vec3(middle.x + 80.0f, -200.0f, middle.y)));
}
