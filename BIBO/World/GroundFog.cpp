#include "GroundFog.hpp"

#include <algorithm>
#include <cmath>

namespace bibo::world {

namespace {
// Faster than this a body was moved (e.g. back to the start), it did not run
const float kTeleportSpeed = 40.0f;
// The simulation never catches up more than this at once (e.g. after loading)
const float kMaxStepTime = 0.25f;

float Smoothstep(float edge0, float edge1, float x) {
  float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}
}  // namespace

void GroundFog::Update(float time_delta,
                       const std::vector<FoliageInteraction::Body>& bodies,
                       glm::vec3 bear) {
  step_time_ = std::min(step_time_ + time_delta, kMaxStepTime);
  if (tracked_.size() != bodies.size()) {
    tracked_.assign(bodies.size(), Tracked());
  }
  for (std::size_t i = 0; i < bodies.size(); ++i) {
    const FoliageInteraction::Body& body = bodies[i];
    Tracked& track = tracked_[i];
    if (!body.present) {
      track.valid = false;
      continue;
    }
    if (track.valid && time_delta > 0.0f) {
      glm::vec3 moved = body.center - track.position;
      glm::vec2 velocity = glm::vec2(moved.x, moved.z) / time_delta;
      if (glm::length(moved) / time_delta > kTeleportSpeed) {
        track.velocity = glm::vec2(0.0f);
      } else {
        // Smoothed, the position of an animal jitters a bit from frame to frame
        track.velocity = glm::mix(track.velocity, velocity,
                                  std::min(1.0f, time_delta * 12.0f));
      }
    } else if (!track.valid) {
      track.velocity = glm::vec2(0.0f);
    }
    track.position = body.center;
    track.valid = true;
  }

  // The field is centered on the bear and moves in whole texels, so the fog in
  // it does not blur when it moves
  const float texel = kFieldExtent / static_cast<float>(kFieldTexels);
  glm::vec2 corner = glm::vec2(bear.x, bear.z) - 0.5f * kFieldExtent;
  field_origin_ = glm::floor(corner / texel) * texel;

  // The bodies in the field, the closest to the bear first
  std::vector<std::pair<float, Stirrer>> candidates;
  for (std::size_t i = 0; i < bodies.size(); ++i) {
    const FoliageInteraction::Body& body = bodies[i];
    glm::vec2 position(body.center.x, body.center.z);
    if (!body.present ||
        glm::any(glm::lessThan(position + body.radius, field_origin_)) ||
        glm::any(glm::greaterThan(position - body.radius,
                                  field_origin_ + kFieldExtent))) {
      continue;
    }
    Stirrer stirrer;
    stirrer.center = body.center;
    stirrer.radius = body.radius;
    stirrer.velocity = tracked_[i].velocity;
    candidates.push_back(
        {glm::length(position - glm::vec2(bear.x, bear.z)), stirrer});
  }
  std::stable_sort(
      candidates.begin(), candidates.end(),
      [](const auto& a, const auto& b) { return a.first < b.first; });
  stirrers_.clear();
  for (std::size_t i = 0;
       i < candidates.size() && i < static_cast<std::size_t>(kMaxStirrers);
       ++i) {
    stirrers_.push_back(candidates[i].second);
  }
}

void GroundFog::FillFrameUniforms(render::FrameUniforms& uniforms) const {
  uniforms.ground_fog = glm::vec4(kDensity, kLayerHeight, kDrawDistance, 0.0f);
  uniforms.ground_fog_field =
      glm::vec4(field_origin_, kFieldExtent, 1.0f / kFieldExtent);
}

float GroundFog::TakeStepTime() {
  float time = step_time_;
  step_time_ = 0.0f;
  return time;
}

float GroundFog::Amount(float height, float surroundings, float inland,
                        float sea_level, bool under_roof) {
  if (under_roof) {
    return 0.0f;
  }
  // The mist gathers in the hollows and lies on the low ground and the water
  // close to the coast, the slopes only have a thin veil and the mountain tops
  // stick out of it
  float hollow = Smoothstep(-3.0f, 6.0f, surroundings - height);
  float above_sea = height - sea_level;
  float lowland = 1.0f - Smoothstep(8.0f, 40.0f, above_sea);
  float amount = (0.3f + 0.7f * hollow) * (0.35f + 0.65f * lowland);
  amount *= 1.0f - Smoothstep(45.0f, 65.0f, above_sea);
  // Over the sea it thins out a little way from the coast
  amount *= Smoothstep(-35.0f, -8.0f, inland);
  return std::clamp(amount, 0.0f, 1.0f);
}

std::vector<float> GroundFog::Surroundings(const std::vector<float>& heights,
                                           int size, int radius) {
  // Separable: along the rows, then along the columns, each with a running sum
  auto blur = [size, radius](const std::vector<float>& input, bool rows) {
    std::vector<float> output(input.size());
    auto at = [&](int line, int i) {
      i = std::clamp(i, 0, size - 1);
      std::size_t index = rows ? static_cast<std::size_t>(line) * size + i
                               : static_cast<std::size_t>(i) * size + line;
      return index;
    };
    float count = static_cast<float>(2 * radius + 1);
    for (int line = 0; line < size; ++line) {
      double sum = 0.0;
      for (int i = -radius; i <= radius; ++i) {
        sum += input[at(line, i)];
      }
      for (int i = 0; i < size; ++i) {
        output[at(line, i)] = static_cast<float>(sum) / count;
        sum += input[at(line, i + radius + 1)] - input[at(line, i - radius)];
      }
    }
    return output;
  };
  return blur(blur(heights, true), false);
}

std::vector<float> GroundFog::Lowest(const std::vector<float>& heights,
                                     int size, int radius) {
  // Separable like the blur (the lowest of a square is the lowest of the
  // lowest of its rows)
  auto erode = [size, radius](const std::vector<float>& input, bool rows) {
    std::vector<float> output(input.size());
    for (int line = 0; line < size; ++line) {
      for (int i = 0; i < size; ++i) {
        float lowest = input[rows ? static_cast<std::size_t>(line) * size + i
                                  : static_cast<std::size_t>(i) * size + line];
        for (int j = std::max(i - radius, 0);
             j <= std::min(i + radius, size - 1); ++j) {
          lowest = std::min(
              lowest, input[rows ? static_cast<std::size_t>(line) * size + j
                                 : static_cast<std::size_t>(j) * size + line]);
        }
        output[rows ? static_cast<std::size_t>(line) * size + i
                    : static_cast<std::size_t>(i) * size + line] = lowest;
      }
    }
    return output;
  };
  return erode(erode(heights, true), false);
}

}  // namespace bibo::world
