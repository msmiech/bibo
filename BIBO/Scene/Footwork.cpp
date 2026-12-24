#include "Footwork.hpp"

#include <algorithm>
#include <cmath>

#include "../Util/Math.hpp"

namespace bibo::scene {

using math::kPi;
using math::kUp;
using math::Smooth;

namespace {
// Slower than this it stands (world units per second)
const float kStandingSpeed = 0.08f;
// Seconds a step takes that is not part of the gait (it turns on the spot, or
// puts its feet together when it stops)
const float kStepTime = 0.16f;
// A standing animal puts a foot back under its body when it is this far from
// there (part of the stride)
const float kStandTolerance = 0.1f;
// A foot on the ground is never further from where the gait wants it than this
// (part of the way it goes on the ground): it is moved along then. Only at the
// first step, in sharp turns and when an update was long.
const float kSlack = 0.6f;
}  // namespace

Footwork::Footwork(const std::array<glm::vec3, kFeet>& homes) : homes_(homes) {}

void Footwork::Place(const Body& body, const Surface& surface) {
  phase_ = 0.0f;
  for (int i = 0; i < kFeet; ++i) {
    Stand(feet_[i], body.position + body.rotation * homes_[i], surface);
  }
}

void Footwork::Lift(Foot& foot, float when) {
  foot.from = foot.ground;
  foot.lifted = when;
  foot.swing = 0.0f;
}

void Footwork::Swing(Foot& foot, glm::vec3 landing, float height, glm::vec3 up,
                     const Surface& surface) {
  foot.ground = surface(glm::mix(foot.from, landing, Smooth(foot.swing)));
  // Quickly up, then forward and down
  float arc = std::sin(kPi * std::pow(foot.swing, 0.8f));
  foot.position = foot.ground + up * (height * arc);
}

void Footwork::Stand(Foot& foot, glm::vec3 at, const Surface& surface) {
  foot.ground = foot.position = foot.from = surface(at);
  foot.swing = -1.0f;
}

void Footwork::Update(float time_delta, const Body& body, glm::vec3 velocity,
                      const Gait& gait, const Surface& surface) {
  const glm::vec3 up = body.rotation * kUp;
  const float speed = glm::length(velocity);
  if (speed < kStandingSpeed) {
    int stepping = 0;
    for (Foot& foot : feet_) {
      stepping += foot.swing >= 0.0f ? 1 : 0;
    }
    for (int i = 0; i < kFeet; ++i) {
      Foot& foot = feet_[i];
      glm::vec3 home = body.position + body.rotation * homes_[i];
      float distance = glm::distance(foot.ground, home);
      if (foot.swing < 0.0f && distance > kStandTolerance * gait.stride &&
          (stepping == 0 || distance > 0.5f * gait.stride)) {
        Lift(foot, 0.0f);  // one after the other
        ++stepping;
      }
      if (foot.swing >= 0.0f) {
        foot.swing += time_delta / kStepTime;
        if (foot.swing >= 1.0f) {
          Stand(foot, home, surface);
        } else {
          Swing(foot, home, 0.6f * gait.lift, up, surface);
        }
      }
    }
    return;
  }

  phase_ += speed * time_delta / gait.stride;
  phase_ -= std::floor(phase_);
  const glm::vec3 direction = velocity / speed;
  const float on_ground = gait.duty * gait.stride;
  for (int i = 0; i < kFeet; ++i) {
    Foot& foot = feet_[i];
    float t = phase_ - gait.offsets[i];
    t -= std::floor(t);
    glm::vec3 home = body.position + body.rotation * homes_[i];
    if (t < gait.duty) {
      // On the ground: from ahead of its home to behind it
      glm::vec3 wanted =
          home + direction * (on_ground * (0.5f - t / gait.duty));
      if (foot.swing >= 0.0f) {
        Stand(foot, wanted, surface);
      }
      glm::vec3 offset = foot.ground - wanted;
      float slack = kSlack * on_ground;
      if (glm::length(offset) > slack) {
        Stand(foot, wanted + offset * (slack / glm::length(offset)), surface);
      }
    } else {
      if (foot.swing < 0.0f) {
        // (late if the gait just changed)
        Lift(foot, std::min(t, 0.95f));
      }
      foot.swing =
          std::clamp((t - foot.lifted) / (1.0f - foot.lifted), 0.0f, 1.0f);
      // Where its home will be when it is put down, and half a step ahead
      float ahead = (1.0f - t) * gait.stride + 0.5f * on_ground;
      Swing(foot, home + direction * ahead, gait.lift, up, surface);
    }
  }
}

}  // namespace bibo::scene
