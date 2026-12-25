#ifndef BIBO_SCENE_EFFECTS_HPP_
#define BIBO_SCENE_EFFECTS_HPP_
#include <cstddef>
#include <cstdint>
#include <glm/glm.hpp>
#include <random>
#include <vector>

namespace bibo {
namespace scene {
/**
 * Small particles that show the player that something happened: dust under the
 * paws, spray on the water, sparkles, confetti, rings. One pool for all of
 * them, a full pool drops the oldest ones, so the effects never cost more than
 * kMaxParticles. Only the motion, the EffectsRenderer draws them.
 */
class Effects {
 public:
  // The shader draws the shapes (Shader/particle.frag has the same numbers)
  enum class Shape {
    kSoft = 0,    // a round puff
    kSpark = 1,   // a star with four points and a glow
    kRing = 2,    // a ring that faces the camera
    kGroundRing,  // a ring that lies on the ground or on the water
    kPaper,       // a small tumbling rectangle (confetti)
    kDrop,        // a drop of water
    kLeaf,        // a tumbling leaf
    kStar         // a solid star with five points
  };

  struct Particle {
    glm::vec3 position = glm::vec3(0.0f);
    glm::vec3 velocity = glm::vec3(0.0f);
    glm::vec3 color = glm::vec3(1.0f);  // linear
    // It shines by itself this much (0: lit by the sky and the sun like the
    // snow)
    float glow = 0.0f;
    float opacity = 1.0f;
    float start_size = 0.1f, end_size = 0.1f;  // radius
    float age = 0.0f, lifetime = 1.0f;
    float gravity = 0.0f;  // m/s^2 downwards (negative: it rises)
    float drag = 0.0f;     // 1/s
    float rotation = 0.0f, spin = 0.0f;
    float floor = -1e9f;  // it disappears below (e.g. the water)
    Shape shape = Shape::kSoft;

    float GetSize() const {
      return glm::mix(start_size, end_size, age / lifetime);
    }
    /**
     * Fades in for a moment, then out until the end
     */
    float GetOpacity() const;
  };

  static constexpr std::size_t kMaxParticles = 1500;

  /**
   * @param seed The effects are the same every time for the same seed
   */
  explicit Effects(std::uint32_t seed = 77u) : random_(seed) {}

  void Update(float time_delta);
  void Clear() { particles_.clear(); }
  const std::vector<Particle>& GetParticles() const { return particles_; }
  void Add(const Particle& particle);

  /**
   * Dust, snow or sand that something throws up from the ground
   * @param strength 0 to 1: how much and how far
   */
  void Dust(glm::vec3 ground, glm::vec3 color, float strength);
  /**
   * Water splashing up
   * @param surface On the water surface
   * @param strength 0 to 1
   */
  void Spray(glm::vec3 surface, float strength);
  /**
   * The blow of a whale: a tall cloud of mist (a part of it, call it for as
   * long as it blows)
   * @param strength 0 to 1: how high
   */
  void Blow(glm::vec3 hole, float strength);
  /**
   * Sparkles that burst out of a point
   */
  void Burst(glm::vec3 center, glm::vec3 color, int count, float speed);
  /**
   * A single sparkle that drifts and goes out, e.g. the trail behind something
   */
  void Glitter(glm::vec3 position, glm::vec3 color, float spread);
  /**
   * A ring that grows
   * @param flat It lies on the ground, otherwise it faces the camera
   */
  void Ring(glm::vec3 center, glm::vec3 color, float radius, bool flat);
  /**
   * Colorful bits of paper that shoot up and flutter down
   */
  void Confetti(glm::vec3 center, int count);

 private:
  float Uniform(float from, float to);
  /**
   * @return A direction, evenly spread over the sphere
   */
  glm::vec3 Direction();

  std::vector<Particle> particles_;
  std::mt19937 random_;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_EFFECTS_HPP_
