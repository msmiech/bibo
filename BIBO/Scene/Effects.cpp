#include "Effects.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "../Util/Math.hpp"

namespace bibo::scene {

using glm::vec3;
using math::kTau;

namespace {
const vec3 kWaterColor(0.75f, 0.88f, 1.0f);
const vec3 kConfettiColors[] = {
    vec3(1.0f, 0.55f, 0.05f), vec3(0.9f, 0.12f, 0.1f), vec3(0.15f, 0.55f, 0.9f),
    vec3(0.25f, 0.75f, 0.15f), vec3(0.85f, 0.25f, 0.75f)};
// Of the lifetime of a particle: it fades in, and it begins to fade out
const float kFadeIn = 0.08f, kFadeOut = 0.45f;
}  // namespace

float Effects::Particle::GetOpacity() const {
  float t = age / lifetime;
  return opacity * math::Smooth(t / kFadeIn) *
         (1.0f - math::Smooth((t - kFadeOut) / (1.0f - kFadeOut)));
}

float Effects::Uniform(float from, float to) {
  return math::Uniform(random_, from, to);
}

vec3 Effects::Direction() {
  float height = Uniform(-1.0f, 1.0f);
  float angle = Uniform(0.0f, kTau);
  float radius = std::sqrt(1.0f - height * height);
  return vec3(radius * std::cos(angle), height, radius * std::sin(angle));
}

void Effects::Add(const Particle& particle) {
  if (particles_.size() >= kMaxParticles) {
    particles_.erase(particles_.begin(),
                     particles_.begin() + kMaxParticles / 8);
  }
  particles_.push_back(particle);
}

void Effects::Update(float time_delta) {
  if (time_delta <= 0.0f) {
    return;
  }
  for (Particle& particle : particles_) {
    particle.age += time_delta;
    particle.velocity.y -= particle.gravity * time_delta;
    particle.velocity *= std::exp(-particle.drag * time_delta);
    particle.position += particle.velocity * time_delta;
    particle.rotation += particle.spin * time_delta;
  }
  std::erase_if(particles_, [](const Particle& particle) {
    return particle.age >= particle.lifetime ||
           particle.position.y < particle.floor;
  });
}

void Effects::Dust(vec3 ground, vec3 color, float strength) {
  strength = std::clamp(strength, 0.0f, 1.0f);
  const int count = 3 + static_cast<int>(std::lround(15.0f * strength));
  for (int i = 0; i < count; ++i) {
    float angle = Uniform(0.0f, kTau);
    vec3 out(std::cos(angle), 0.0f, std::sin(angle));
    Particle particle;
    particle.position =
        ground + out * Uniform(0.1f, 0.6f) + math::kUp * Uniform(0.05f, 0.2f);
    particle.velocity = out * Uniform(0.6f, 1.2f + 3.2f * strength) +
                        math::kUp * Uniform(0.3f, 0.9f + 0.9f * strength);
    particle.color = color * Uniform(0.5f, 0.7f);
    particle.opacity = 0.26f + 0.24f * strength;
    particle.start_size = Uniform(0.2f, 0.32f);
    particle.end_size = Uniform(0.55f, 0.8f + 0.6f * strength);
    particle.lifetime = Uniform(0.45f, 0.8f + 0.5f * strength);
    particle.drag = 3.0f;
    particle.gravity = 0.4f;
    particle.spin = Uniform(-1.0f, 1.0f);
    Add(particle);
  }
}

void Effects::Blow(vec3 hole, float strength) {
  strength = std::clamp(strength, 0.0f, 1.0f);
  const int puffs = 1 + static_cast<int>(std::lround(4.0f * strength));
  const float height = glm::mix(0.3f, 1.0f, strength);
  for (int i = 0; i < puffs; ++i) {
    Particle mist;
    mist.position = hole;
    mist.velocity = vec3(Uniform(-0.9f, 0.9f), Uniform(6.0f, 12.0f) * height,
                         Uniform(-0.9f, 0.9f));
    mist.color = vec3(0.85f, 0.93f, 1.0f);
    mist.opacity = 0.5f;
    mist.start_size = 0.3f;
    mist.end_size = Uniform(1.0f, 1.9f) * height;
    mist.lifetime = Uniform(1.0f, 1.9f);
    mist.drag = 1.5f;
    mist.gravity = 2.5f;
    Add(mist);
  }
}

void Effects::Spray(vec3 surface, float strength) {
  strength = std::clamp(strength, 0.0f, 1.0f);
  const int drops = 5 + static_cast<int>(std::lround(40.0f * strength));
  for (int i = 0; i < drops; ++i) {
    float angle = Uniform(0.0f, kTau);
    vec3 out(std::cos(angle), 0.0f, std::sin(angle));
    Particle particle;
    particle.shape = Shape::kDrop;
    particle.position = surface + out * Uniform(0.1f, 0.3f + 0.6f * strength);
    particle.velocity = out * Uniform(0.4f, 1.0f + 2.5f * strength) +
                        math::kUp * Uniform(1.2f, 2.0f + 5.5f * strength);
    particle.color = kWaterColor;
    particle.opacity = 0.85f;
    particle.start_size = Uniform(0.03f, 0.06f + 0.05f * strength);
    particle.end_size = 0.6f * particle.start_size;
    particle.lifetime = 1.6f;
    particle.gravity = 11.0f;
    particle.floor = surface.y - 0.1f;
    Add(particle);
  }
  // The mist of the splash
  const int puffs = static_cast<int>(8.0f * strength);
  for (int i = 0; i < puffs; ++i) {
    vec3 out = Direction();
    Particle particle;
    // Above the water all the time, it would be cut off there
    particle.position = surface + vec3(0.5f * out.x, 0.6f, 0.5f * out.z);
    particle.velocity =
        vec3(out.x, 0.0f, out.z) * 1.6f + math::kUp * Uniform(1.2f, 2.8f);
    particle.color = kWaterColor;
    particle.opacity = 0.28f;
    particle.start_size = 0.2f;
    particle.end_size = Uniform(0.5f, 0.9f);
    particle.lifetime = Uniform(0.4f, 0.8f);
    particle.drag = 2.5f;
    Add(particle);
  }
}

void Effects::Burst(vec3 center, vec3 color, int count, float speed) {
  for (int i = 0; i < count; ++i) {
    Particle particle;
    particle.shape = Shape::kSpark;
    particle.position = center;
    particle.velocity = Direction() * (speed * Uniform(0.35f, 1.0f));
    particle.color = color;
    particle.glow = 1.0f;
    particle.start_size = Uniform(0.1f, 0.22f);
    particle.end_size = 0.02f;
    particle.lifetime = Uniform(0.5f, 1.1f);
    particle.drag = 2.8f;
    particle.gravity = 1.5f;
    particle.rotation = Uniform(0.0f, kTau);
    particle.spin = Uniform(-3.0f, 3.0f);
    Add(particle);
  }
}

void Effects::Glitter(vec3 position, vec3 color, float spread) {
  Particle particle;
  particle.shape = Shape::kSpark;
  particle.position = position + Direction() * Uniform(0.0f, spread);
  particle.velocity = Direction() * 0.25f;
  particle.color = color;
  particle.glow = 1.0f;
  particle.start_size = Uniform(0.06f, 0.14f);
  particle.end_size = 0.01f;
  particle.lifetime = Uniform(0.5f, 1.0f);
  particle.gravity = 0.3f;
  particle.rotation = Uniform(0.0f, kTau);
  Add(particle);
}

void Effects::Ring(vec3 center, vec3 color, float radius, bool flat) {
  Particle particle;
  particle.shape = flat ? Shape::kGroundRing : Shape::kRing;
  particle.position = center;
  particle.color = color;
  particle.glow = 1.0f;
  particle.opacity = 0.55f;
  particle.start_size = 0.15f * radius;
  particle.end_size = radius;
  particle.lifetime = 0.55f;
  Add(particle);
}

void Effects::Confetti(vec3 center, int count) {
  for (int i = 0; i < count; ++i) {
    vec3 out = Direction();
    Particle particle;
    particle.shape = Shape::kPaper;
    particle.position = center + out * 0.3f;
    particle.velocity = vec3(out.x * 3.6f, Uniform(5.0f, 10.0f), out.z * 3.6f);
    particle.color = kConfettiColors[random_() % std::size(kConfettiColors)];
    particle.start_size = particle.end_size = Uniform(0.06f, 0.11f);
    particle.lifetime = Uniform(2.2f, 3.6f);
    particle.drag = 1.7f;
    particle.gravity = 5.0f;
    particle.rotation = Uniform(0.0f, kTau);
    particle.spin = Uniform(-9.0f, 9.0f);
    Add(particle);
  }
}

}  // namespace bibo::scene
