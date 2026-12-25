#ifndef BIBO_WORLD_DAYCYCLE_HPP_
#define BIBO_WORLD_DAYCYCLE_HPP_
#include <glm/glm.hpp>

namespace bibo {
namespace world {
/**
 * Sun, moon, sky and weather of the island at a time of the day (DayCycle): by
 * day the golden light of a low polar sun, at dusk and dawn a glow at the
 * horizon, at night the cool light of the moon under the stars and the polar
 * lights, in the morning mist in the valleys
 */
struct Atmosphere {
  // Direction towards the light that casts the shadows (the sun, the moon at
  // night), always a bit above the horizon
  glm::vec3 to_sun = glm::vec3(0.0f, 1.0f, 0.0f);
  glm::vec3 sun_color = glm::vec3(0.0f);  // its radiance
  // Where the sun and the moon really are (also below the horizon)
  glm::vec3 sun_position = glm::vec3(0.0f, 1.0f, 0.0f);
  glm::vec3 moon_position = glm::vec3(0.0f, -1.0f, 0.0f);
  // The sky above and at the horizon, the haze at the horizon on the side of
  // the sun and opposite of it
  glm::vec3 zenith = glm::vec3(0.045f, 0.13f, 0.42f);
  glm::vec3 horizon = glm::vec3(0.40f, 0.56f, 0.86f);
  glm::vec3 warm_horizon = glm::vec3(1.30f, 0.74f, 0.36f);
  glm::vec3 pink_horizon = glm::vec3(0.86f, 0.60f, 0.70f);
  // The light that the air scatters around the sun
  glm::vec3 sun_glow = glm::vec3(5.6f, 4.368f, 2.8f);
  glm::vec3 cloud_light = glm::vec3(1.0f);  // 1: as on a sunny day
  float stars = 0.0f;                       // 0 by day to 1 at night
  float moon = 0.0f;                        // how bright the moon is
  float aurora_intensity = 1.0f;
  // how much of the upper sides of the trees and stones is covered with snow
  float snow_on_objects = 0.3f;
  float fog_density = 0.0011f;  // at the sea level
  float fog_falloff = 0.012f;   // the fog gets thinner with the height
  float fog_maximum = 0.93f;
  float fog_sun_scattering = 0.25f;
  float ground_fog = 1.0f;  // how thick the mist low over the ground is
  glm::vec2 wind_direction = glm::normalize(glm::vec2(0.8f, 0.6f));
  float wind_strength = 1.0f;

  /**
   * A sunny day
   * @param elevation Of the sun above the horizon (degrees)
   * @param azimuth Of the sun, from +z towards +x (degrees)
   */
  static Atmosphere PolarDay(float elevation = 26.0f, float azimuth = 40.0f);
};

/**
 * The time of the day on the island. The sun rises at 6 over the sea in the
 * east (+x), is highest at 12 in the south (+z) and sets at 18, the moon is
 * across from it. A day takes a while, the night is shorter. Only the clock and
 * what the sky is like (a function of the time), it needs no window.
 */
class DayCycle {
 public:
  static constexpr float kSunrise = 6.0f, kNoon = 12.0f, kSunset = 18.0f;
  // The light most of the island was made for: a low golden sun
  static constexpr float kMorning = 9.64f;
  // How long an hour takes (seconds) while the sun is up, and at night
  static constexpr float kDaySeconds = 60.0f, kNightSeconds = 32.0f;

  explicit DayCycle(float hour = kMorning) { SetHour(hour); }

  /**
   * The time passes
   */
  void Update(float time_delta);
  /**
   * @param hour Of the day, 24 and more is the next day
   */
  void SetHour(float hour);
  float GetHour() const { return hour_; }
  /**
   * @return true between sunset and sunrise
   */
  bool IsNight() const { return hour_ < kSunrise || hour_ >= kSunset; }

  /**
   * @return Direction towards the sun, below the horizon at night
   */
  static glm::vec3 SunAt(float hour);
  static glm::vec3 MoonAt(float hour);
  /**
   * How much mist lies in the valleys: 1 before the sunrise, 0 from the middle
   * of the morning until the night
   */
  static float MistAt(float hour);
  /**
   * @param mist 0 to 1, see MistAt
   */
  static Atmosphere AtmosphereAt(float hour, float mist);
  static Atmosphere AtmosphereAt(float hour) {
    return AtmosphereAt(hour, MistAt(hour));
  }

 private:
  float hour_ = kMorning;
};
}  // namespace world
}  // namespace bibo

#endif  // BIBO_WORLD_DAYCYCLE_HPP_
