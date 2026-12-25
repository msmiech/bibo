#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <glm/glm.hpp>

#include "World/DayCycle.hpp"

using bibo::world::Atmosphere;
using bibo::world::DayCycle;
using glm::vec3;

TEST_CASE("The sun rises in the east, is highest at noon and sets in the west",
          "[world][daycycle]") {
  for (float hour = 0.0f; hour < 24.0f; hour += 0.25f) {
    CAPTURE(hour);
    const vec3 sun = DayCycle::SunAt(hour);
    CHECK(std::abs(glm::length(sun) - 1.0f) < 1e-4f);
    CHECK(std::abs(glm::length(DayCycle::MoonAt(hour)) - 1.0f) < 1e-4f);
    CHECK(sun.y <= DayCycle::SunAt(DayCycle::kNoon).y + 1e-5f);
    if (hour > DayCycle::kSunrise + 0.1f && hour < DayCycle::kSunset - 0.1f) {
      CHECK(sun.y > 0.0f);
      CHECK_FALSE(DayCycle(hour).IsNight());
    } else if (hour < DayCycle::kSunrise - 0.1f ||
               hour > DayCycle::kSunset + 0.1f) {
      CHECK(sun.y < 0.0f);
      CHECK(DayCycle(hour).IsNight());
      // the moon is up while the sun is not
      CHECK(DayCycle::MoonAt(hour).y > 0.0f);
    }
  }
  const vec3 rise = DayCycle::SunAt(DayCycle::kSunrise);
  CHECK(rise.x > 0.99f);
  CHECK(std::abs(rise.y) < 1e-4f);
  CHECK(DayCycle::SunAt(DayCycle::kSunset).x < -0.99f);
  // a polar sun: low, also at noon
  CHECK(DayCycle::SunAt(DayCycle::kNoon).y < std::sin(glm::radians(40.0f)));
}

TEST_CASE("The clock goes on, the nights pass faster than the days",
          "[world][daycycle]") {
  DayCycle cycle;
  CHECK(cycle.GetHour() == DayCycle::kMorning);
  CHECK_FALSE(cycle.IsNight());
  cycle.Update(DayCycle::kDaySeconds);
  CHECK_THAT(cycle.GetHour(),
             Catch::Matchers::WithinAbs(DayCycle::kMorning + 1.0f, 1e-3));

  cycle.SetHour(22.0f);
  cycle.Update(DayCycle::kNightSeconds);
  CHECK_THAT(cycle.GetHour(), Catch::Matchers::WithinAbs(23.0, 1e-3));
  CHECK(DayCycle::kNightSeconds < DayCycle::kDaySeconds);

  // midnight
  cycle.Update(1.5f * DayCycle::kNightSeconds);
  CHECK_THAT(cycle.GetHour(), Catch::Matchers::WithinAbs(0.5, 1e-3));
  cycle.SetHour(30.0f);
  CHECK_THAT(cycle.GetHour(), Catch::Matchers::WithinAbs(6.0, 1e-3));
  cycle.SetHour(-1.0f);
  CHECK_THAT(cycle.GetHour(), Catch::Matchers::WithinAbs(23.0, 1e-3));

  // A whole day in the steps of the frames
  cycle.SetHour(12.0f);
  float seconds = 0.0f, previous = cycle.GetHour();
  bool next_day = false;
  while (!next_day || cycle.GetHour() < 12.0f) {
    cycle.Update(1.0f / 60.0f);
    seconds += 1.0f / 60.0f;
    next_day = next_day || cycle.GetHour() < previous;
    previous = cycle.GetHour();
    REQUIRE(seconds < 3600.0f);
  }
  CHECK_THAT(
      seconds,
      Catch::Matchers::WithinRel(
          12.0f * (DayCycle::kDaySeconds + DayCycle::kNightSeconds), 0.02f));
}

TEST_CASE("The light and the sky change smoothly over the whole day",
          "[world][daycycle]") {
  // The steps are about as long as a tenth of a second
  const float step = 0.002f;
  Atmosphere before = DayCycle::AtmosphereAt(0.0f);
  for (float hour = step; hour <= 24.0f; hour += step) {
    const Atmosphere now = DayCycle::AtmosphereAt(hour);
    CAPTURE(hour);
    // The light may only turn from the moon to the sun and back while there is
    // none
    const float light = std::max(before.sun_color.g, now.sun_color.g);
    REQUIRE(
        (light < 0.05f || glm::distance(before.to_sun, now.to_sun) < 0.01f));
    REQUIRE(glm::distance(before.sun_color, now.sun_color) < 0.08f);
    REQUIRE(glm::distance(before.zenith, now.zenith) < 0.01f);
    REQUIRE(glm::distance(before.horizon, now.horizon) < 0.01f);
    REQUIRE(glm::distance(before.warm_horizon, now.warm_horizon) < 0.02f);
    REQUIRE(glm::distance(before.sun_glow, now.sun_glow) < 0.05f);
    REQUIRE(std::abs(before.stars - now.stars) < 0.01f);
    REQUIRE(std::abs(before.moon - now.moon) < 0.01f);
    REQUIRE(std::abs(before.fog_density - now.fog_density) < 0.001f);
    // Never from below, never so flat that the shadows are endless
    REQUIRE(now.to_sun.y > 0.05f);
    REQUIRE(std::abs(glm::length(now.to_sun) - 1.0f) < 1e-3f);
    REQUIRE(glm::all(glm::greaterThanEqual(now.sun_color, vec3(0.0f))));
    before = now;
  }
}

TEST_CASE("Day, night and dawn look different", "[world][daycycle]") {
  const Atmosphere morning = DayCycle::AtmosphereAt(DayCycle::kMorning);
  const Atmosphere night = DayCycle::AtmosphereAt(0.0f);
  const Atmosphere dawn = DayCycle::AtmosphereAt(5.5f);
  const Atmosphere sunset = DayCycle::AtmosphereAt(DayCycle::kSunset - 0.2f);

  // The game starts in the light that the island was made for
  const Atmosphere polar_day = Atmosphere::PolarDay();
  CHECK(glm::dot(morning.to_sun, polar_day.to_sun) >
        std::cos(glm::radians(12.0f)));
  CHECK(glm::distance(morning.sun_color, polar_day.sun_color) < 0.3f);
  CHECK(glm::distance(morning.zenith, polar_day.zenith) < 0.02f);
  CHECK(morning.stars == 0.0f);

  // Night: moonlight, cool and much weaker, but not black, stars
  CHECK(night.sun_color.g < 0.35f * morning.sun_color.g);
  CHECK(night.sun_color.g > 0.1f);
  CHECK(night.sun_color.b > night.sun_color.r);
  CHECK(night.horizon.g < 0.2f * morning.horizon.g);
  CHECK(night.stars > 0.9f);
  CHECK(night.moon > 0.9f);
  CHECK(glm::dot(night.to_sun, DayCycle::MoonAt(0.0f)) > 0.99f);

  // The sunset is redder than the day
  CHECK(sunset.sun_color.r / sunset.sun_color.b >
        1.3f * morning.sun_color.r / morning.sun_color.b);

  // Mist before the sunrise, gone in the middle of the morning
  CHECK(DayCycle::MistAt(5.5f) == 1.0f);
  CHECK(DayCycle::MistAt(DayCycle::kMorning) == 0.0f);
  CHECK(DayCycle::MistAt(21.0f) == 0.0f);
  CHECK(DayCycle::MistAt(0.0f) == 0.0f);
  CHECK(dawn.fog_density > 5.0f * morning.fog_density);
  CHECK(dawn.ground_fog > morning.ground_fog);
  // It lies in the valleys: 30 units higher there is far less of it
  CHECK(std::exp(-30.0f * dawn.fog_falloff) < 0.1f);
}
