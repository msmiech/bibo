#include "DayCycle.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace bibo::world {

using glm::mix;
using glm::smoothstep;
using glm::vec3;

namespace {
// How high the sun is at noon (degrees)
const float kNoonElevation = 32.0f;
// The light is never flatter than this (degrees): the shadows would be endless
const float kLowestLight = 4.0f;
const float kSunRadiance = 5.6f;
// The moonlight: cool, and far brighter than a real moon, so that the player
// sees where the bear goes
const vec3 kMoonColor(0.50f, 0.68f, 1.0f);
const float kMoonRadiance = 1.15f;
// The moon is a bit higher than right across from the sun
const float kMoonRise = 0.28f;

// What the sky is like for a height of the sun (degrees above the horizon)
struct SkyKey {
  float elevation;
  vec3 zenith, horizon, warm, pink;
  vec3 glow;       // color of the sun and of the air around it
  float strength;  // of the glow (1: a sunny day)
  float sunlight;  // of the light on the ground (1: a sunny day)
  vec3 clouds;
  float stars;
};
const SkyKey kSky[] = {
    // Night
    {-16.0f,
     {0.009f, 0.018f, 0.055f},
     {0.026f, 0.044f, 0.095f},
     {0.030f, 0.044f, 0.090f},
     {0.024f, 0.040f, 0.090f},
     {1.0f, 0.4f, 0.2f},
     0.0f,
     0.0f,
     {0.045f, 0.065f, 0.120f},
     1.0f},
    // The first light
    {-8.0f,
     {0.016f, 0.036f, 0.115f},
     {0.070f, 0.100f, 0.190f},
     {0.420f, 0.190f, 0.120f},
     {0.095f, 0.090f, 0.170f},
     {1.0f, 0.40f, 0.18f},
     0.02f,
     0.0f,
     {0.200f, 0.140f, 0.190f},
     0.55f},
    // Just before the sunrise
    {-1.5f,
     {0.034f, 0.080f, 0.230f},
     {0.210f, 0.240f, 0.390f},
     {1.300f, 0.520f, 0.210f},
     {0.420f, 0.280f, 0.390f},
     {1.0f, 0.44f, 0.18f},
     0.45f,
     0.0f,
     {0.850f, 0.460f, 0.440f},
     0.06f},
    // The sun is on the horizon
    {3.0f,
     {0.042f, 0.110f, 0.320f},
     {0.330f, 0.400f, 0.580f},
     {1.700f, 0.780f, 0.310f},
     {0.780f, 0.480f, 0.560f},
     {1.0f, 0.54f, 0.23f},
     0.80f,
     0.62f,
     {1.080f, 0.740f, 0.620f},
     0.0f},
    {11.0f,
     {0.045f, 0.125f, 0.390f},
     {0.380f, 0.510f, 0.770f},
     {1.480f, 0.770f, 0.350f},
     {0.850f, 0.570f, 0.660f},
     {1.0f, 0.70f, 0.40f},
     0.95f,
     0.90f,
     {1.020f, 0.930f, 0.880f},
     0.0f},
    // A sunny day
    {26.0f,
     {0.045f, 0.130f, 0.420f},
     {0.400f, 0.560f, 0.860f},
     {1.300f, 0.740f, 0.360f},
     {0.860f, 0.600f, 0.700f},
     {1.0f, 0.78f, 0.50f},
     1.0f,
     1.0f,
     {1.0f, 1.0f, 1.0f},
     0.0f},
    {kNoonElevation,
     {0.045f, 0.140f, 0.450f},
     {0.410f, 0.580f, 0.900f},
     {1.160f, 0.760f, 0.450f},
     {0.780f, 0.620f, 0.760f},
     {1.0f, 0.82f, 0.58f},
     1.0f,
     1.03f,
     {1.0f, 1.0f, 1.02f},
     0.0f},
};

SkyKey SkyAt(float elevation) {
  const SkyKey* next = std::ranges::find_if(
      kSky, [&](const SkyKey& key) { return key.elevation >= elevation; });
  if (next == std::begin(kSky)) {
    return *next;
  }
  if (next == std::end(kSky)) {
    return *std::prev(next);
  }
  const SkyKey &a = *std::prev(next), &b = *next;
  const float t = (elevation - a.elevation) / (b.elevation - a.elevation);
  return {elevation,
          mix(a.zenith, b.zenith, t),
          mix(a.horizon, b.horizon, t),
          mix(a.warm, b.warm, t),
          mix(a.pink, b.pink, t),
          mix(a.glow, b.glow, t),
          mix(a.strength, b.strength, t),
          mix(a.sunlight, b.sunlight, t),
          mix(a.clouds, b.clouds, t),
          mix(a.stars, b.stars, t)};
}

// The direction, turned up to the lowest elevation of the light
vec3 AboveHorizon(vec3 direction) {
  const float lowest = std::sin(glm::radians(kLowestLight));
  if (direction.y >= lowest) {
    return direction;
  }
  const glm::vec2 flat = glm::normalize(glm::vec2(direction.x, direction.z)) *
                         std::cos(glm::radians(kLowestLight));
  return vec3(flat.x, lowest, flat.y);
}

float Elevation(vec3 direction) {
  return glm::degrees(std::asin(std::clamp(direction.y, -1.0f, 1.0f)));
}
}  // namespace

Atmosphere Atmosphere::PolarDay(float elevation, float azimuth) {
  Atmosphere atmosphere;
  const float e = glm::radians(elevation), a = glm::radians(azimuth);
  atmosphere.to_sun =
      vec3(std::cos(e) * std::sin(a), std::sin(e), std::cos(e) * std::cos(a));
  atmosphere.sun_position = atmosphere.to_sun;
  atmosphere.sun_color = vec3(1.0f, 0.78f, 0.50f) * kSunRadiance;
  return atmosphere;
}

void DayCycle::Update(float time_delta) {
  const float seconds = IsNight() ? kNightSeconds : kDaySeconds;
  SetHour(hour_ + time_delta / seconds);
}

void DayCycle::SetHour(float hour) {
  hour_ = std::fmod(hour, 24.0f);
  if (hour_ < 0.0f) {
    hour_ += 24.0f;
  }
}

vec3 DayCycle::SunAt(float hour) {
  const float angle = glm::radians(15.0f * (hour - kSunrise));
  const float noon = glm::radians(kNoonElevation);
  return vec3(std::cos(angle), std::sin(angle) * std::sin(noon),
              std::sin(angle) * std::cos(noon));
}

vec3 DayCycle::MoonAt(float hour) {
  return glm::normalize(-SunAt(hour) + vec3(0.0f, kMoonRise, 0.0f));
}

float DayCycle::MistAt(float hour) {
  return smoothstep(2.0f, 4.5f, hour) * (1.0f - smoothstep(6.0f, 8.6f, hour));
}

Atmosphere DayCycle::AtmosphereAt(float hour, float mist) {
  Atmosphere result;
  result.sun_position = SunAt(hour);
  result.moon_position = MoonAt(hour);
  const float elevation = Elevation(result.sun_position);
  const SkyKey sky = SkyAt(elevation);
  result.zenith = sky.zenith;
  result.horizon = sky.horizon;
  result.warm_horizon = sky.warm;
  result.pink_horizon = sky.pink;
  result.sun_glow = sky.glow * (sky.strength * kSunRadiance);
  result.cloud_light = sky.clouds;
  result.stars = sky.stars;
  // The moon shines while it is dark, its light fades before the sun rises (so
  // that the light never jumps from one to the other)
  const float dark = 1.0f - smoothstep(-9.0f, -3.0f, elevation);
  result.moon = 1.0f - 0.85f * smoothstep(-10.0f, 4.0f, elevation);
  if (sky.sunlight > 0.0f) {
    result.to_sun = AboveHorizon(result.sun_position);
    result.sun_color = sky.glow * (sky.sunlight * kSunRadiance);
  } else {
    result.to_sun = AboveHorizon(result.moon_position);
    result.sun_color = kMoonColor * (kMoonRadiance * dark);
  }

  // The mist lies in the valleys and over the sea, the hills are above it
  result.fog_density = mix(result.fog_density, 0.060f, mist);
  result.fog_falloff = mix(result.fog_falloff, 0.095f, mist);
  result.fog_sun_scattering = mix(result.fog_sun_scattering, 0.40f, mist);
  result.ground_fog = mix(1.0f, 1.7f, mist);
  return result;
}

}  // namespace bibo::world
