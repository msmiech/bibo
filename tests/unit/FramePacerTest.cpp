#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "Util/FramePacer.hpp"

using bibo::FramePacer;
using Catch::Matchers::WithinAbs;

namespace {
const double kStep = 1.0 / 60.0;
}

TEST_CASE("Demo frames begin on a fixed schedule however long they take",
          "[demo]") {
  FramePacer pacer(kStep);
  // Each frame takes 5 ms of work: the wait makes up the rest of the step, so
  // frame n begins at n steps (a wait measured from the previous frame only
  // would add the 5 ms to every frame)
  double now = 10.0;
  for (int frame = 0; frame < 100; ++frame) {
    now += pacer.PlanFrame(now);
    CHECK_THAT(now, WithinAbs(10.0 + frame * kStep, 1e-9));
    now += 0.005;
  }
}

TEST_CASE("A late demo frame is made up by the following ones", "[demo]") {
  FramePacer pacer(0.1, 0.25);
  CHECK(pacer.PlanFrame(0.0) == 0.0);
  // The second frame should have begun at 0.1: it begins right away
  CHECK(pacer.PlanFrame(0.15) == 0.0);
  // The third one begins at 0.2 as planned, not a step after the late one
  CHECK_THAT(pacer.PlanFrame(0.16), WithinAbs(0.04, 1e-9));
}

TEST_CASE("After a long stall the demo continues from the late frame",
          "[demo]") {
  FramePacer pacer(0.1, 0.25);
  CHECK(pacer.PlanFrame(0.0) == 0.0);
  // 2 s late (e.g. a minimized window): no rush through the missed 20 frames
  CHECK(pacer.PlanFrame(2.0) == 0.0);
  CHECK_THAT(pacer.PlanFrame(2.01), WithinAbs(0.09, 1e-9));
}

TEST_CASE("The demo waits are not rounded up to the tick of the system timer",
          "[demo]") {
  // A plain sleep of 5 ms took 15.6 ms on Windows (the default tick), every
  // time. Other tests running at the same time may delay some of the sleeps,
  // so only the shortest one has to be precise.
  FramePacer pacer(kStep);
  double shortest = 1.0;
  for (int i = 0; i < 20; ++i) {
    double start = FramePacer::Now();
    pacer.PreciseSleep(0.005);
    double elapsed = FramePacer::Now() - start;
    CHECK(elapsed >= 0.005);
    shortest = std::min(shortest, elapsed);
  }
  CHECK(shortest < 0.008);
}

TEST_CASE("A demo frame does not begin before its time", "[demo]") {
  // How much later the frames begin depends on the load of the machine, the
  // precision is checked by the tests above
  FramePacer pacer(kStep);
  double start = FramePacer::Now();
  for (int frame = 0; frame < 31; ++frame) {
    pacer.WaitForFrame();  // frame 0 begins right away
    CHECK(FramePacer::Now() - start >= frame * kStep);
  }
}
