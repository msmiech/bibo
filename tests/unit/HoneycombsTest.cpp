#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

#include "Scene/Honeycombs.hpp"

using bibo::scene::BearAbilities;
using bibo::scene::Honeycombs;
using glm::vec3;

namespace {
const float kFrame = 1.0f / 60.0f;

/**
 * As many as on the island, in a row, 20 m apart
 */
Honeycombs MakeHoneycombs(int count = Honeycombs::kCount) {
  std::vector<vec3> spots;
  for (int i = 0; i < count; ++i) {
    spots.emplace_back(20.0f * static_cast<float>(i), 1.0f, 0.0f);
  }
  return Honeycombs(spots);
}
}  // namespace

TEST_CASE("The bear collects a honeycomb once", "[honeycombs]") {
  Honeycombs honeycombs = MakeHoneycombs();
  const vec3 there = honeycombs.GetSpot(3);
  // Not while it cannot
  CHECK(honeycombs.Update(kFrame, there, false).empty());
  CHECK(honeycombs.Update(kFrame, there, true) == std::vector<int>{3});
  CHECK(honeycombs.Update(kFrame, there, true).empty());
  CHECK(honeycombs.IsCollected(3));
  CHECK(honeycombs.GetCollectedCount() == 1);
  // It stays collected when the run begins again
  honeycombs.Reset();
  CHECK(honeycombs.IsCollected(3));
}

TEST_CASE("A honeycomb flies to a bear that is close, and back again",
          "[honeycombs]") {
  Honeycombs honeycombs = MakeHoneycombs();
  const vec3 near = honeycombs.GetSpot(0) + vec3(0.0f, 0.0f, 2.3f);
  CHECK(honeycombs.Update(kFrame, near, true).empty());
  CHECK(glm::distance(honeycombs.GetPosition(0), near) < 2.3f);

  SECTION("The bear stays") {
    int collected = 0;
    for (int i = 0; i < 30; ++i) {
      collected +=
          static_cast<int>(honeycombs.Update(kFrame, near, true).size());
    }
    CHECK(collected == 1);
  }
  SECTION("The bear leaves") {
    for (int i = 0; i < 300; ++i) {
      honeycombs.Update(kFrame, vec3(-50.0f, 0.0f, 0.0f), true);
    }
    CHECK(glm::distance(honeycombs.GetPosition(0), honeycombs.GetSpot(0)) <
          0.2f);
  }
}

TEST_CASE("Honeycombs shortly after each other are a row", "[honeycombs]") {
  Honeycombs honeycombs = MakeHoneycombs();
  honeycombs.Update(kFrame, honeycombs.GetSpot(0), true);
  CHECK(honeycombs.GetRow() == 0);
  honeycombs.Update(1.0f, honeycombs.GetSpot(1), true);
  CHECK(honeycombs.GetRow() == 1);
  honeycombs.Update(1.0f, honeycombs.GetSpot(2), true);
  CHECK(honeycombs.GetRow() == 2);
  honeycombs.Update(Honeycombs::kRowTime + 1.0f, honeycombs.GetSpot(3), true);
  CHECK(honeycombs.GetRow() == 0);
}

TEST_CASE("The honey makes the bear better, step by step", "[honeycombs]") {
  Honeycombs honeycombs = MakeHoneycombs();
  CHECK(honeycombs.GetAbilities() == BearAbilities());
  BearAbilities before = honeycombs.GetAbilities();
  int perks = 0;
  for (int i = 0; i < Honeycombs::kCount; ++i) {
    const Honeycombs::Perk* next = honeycombs.GetNextPerk();
    REQUIRE(next != nullptr);
    CHECK(next->needed > i);
    honeycombs.Update(kFrame, honeycombs.GetSpot(i), true);
    const BearAbilities now = honeycombs.GetAbilities();
    CAPTURE(i);
    CHECK(now.swimming >= before.swimming);
    CHECK(now.jumping >= before.jumping);
    CHECK(now.running >= before.running);
    const Honeycombs::Perk* perk = Honeycombs::FindPerk(i + 1);
    CHECK((perk == next) == (next->needed == i + 1));
    if (perk) {
      ++perks;
    } else {
      CHECK(now == before);  // only at a perk
    }
    before = now;
  }
  CHECK(perks == static_cast<int>(Honeycombs::GetPerks().size()));
  CHECK(before.swimming > 1.0f);
  CHECK(before.jumping > 1.0f);
  CHECK(before.running > 1.0f);
  CHECK(honeycombs.GetNextPerk() == nullptr);
}

TEST_CASE("The closest honeycomb that is left", "[honeycombs]") {
  Honeycombs honeycombs = MakeHoneycombs(4);
  CHECK(honeycombs.FindClosest(vec3(21.0f, 0.0f, 0.0f)) == 1);
  honeycombs.Update(kFrame, honeycombs.GetSpot(1), true);
  CHECK(honeycombs.FindClosest(vec3(21.0f, 0.0f, 0.0f)) == 2);
  CHECK(honeycombs.FindClosest(vec3(21.0f, 0.0f, 0.0f),
                               [](vec3 spot) { return spot.x > 50.0f; }) == 3);
  honeycombs.Load("1111");
  CHECK(honeycombs.FindClosest(vec3(0.0f)) == -1);
}

TEST_CASE("The collected honeycombs are saved", "[honeycombs][save]") {
  Honeycombs honeycombs = MakeHoneycombs(4);
  honeycombs.Update(kFrame, honeycombs.GetSpot(2), true);
  CHECK(honeycombs.Save() == "0010");
  Honeycombs again = MakeHoneycombs(4);
  again.Load(honeycombs.Save());
  CHECK(again.IsCollected(2));
  CHECK(again.GetCollectedCount() == 1);
  // A damaged file, or one of an island with a different number of them
  again.Load("x1");
  CHECK(again.GetCollectedCount() == 1);
  CHECK(again.IsCollected(1));
  again.Load("111111111");
  CHECK(again.GetCollectedCount() == 4);
  again.Load("");
  CHECK(again.GetCollectedCount() == 0);
}
