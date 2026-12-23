#ifndef BIBO_SCENE_FUR_HPP_
#define BIBO_SCENE_FUR_HPP_
#include <cstddef>
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

namespace bibo {
namespace fur {
/**
 * Length of the fur (world units) where the fur length of a vertex is 1 (alpha
 * of its color)
 */
const float kMaxLength = 0.13f;
// Width of a strand at its root (world units)
const float kStrandWidth = 0.0075f;

struct SphereCollider {
  glm::vec3 center;
  float radius;
};

/**
 * What the fur collides with and which forces act on it
 */
struct Environment {
  glm::vec3 gravity = glm::vec3(0.0f, -9.81f, 0.0f);
  // acceleration of the fur tips (fur lengths / s^2), varies with gusts
  glm::vec3 wind = glm::vec3(0.0f);
  float time = 0.0f;  // seconds, for the gusts of the wind
  // the fur lies on the ground plane instead of going through it
  bool has_ground = false;
  glm::vec3 ground_point = glm::vec3(0.0f);
  glm::vec3 ground_normal = glm::vec3(0.0f, 1.0f, 0.0f);
  std::vector<SphereCollider> spheres;  // e.g. rocks
};

/**
 * Dynamics of the fur: every vertex of the skin has a guide hair whose tip is a
 * damped spring. It lags behind when the body accelerates (running, stopping,
 * turning, tumbling), hangs down a bit, moves in the wind, lies on the ground
 * and on obstacles, and is ruffled by hits. The rendered strands interpolate
 * the guide hairs of the triangle they grow on (BearRenderer).
 *
 * The bend of a guide hair is its offset: the tip is at position + (normal +
 * offset) * fur length, so the offset is measured in fur lengths and in world
 * space.
 */
class GuideHairs {
 public:
  /**
   * Straightens all hairs and forgets the motion (e.g. after a restart)
   */
  void Reset(const std::vector<glm::vec3>& positions);
  /**
   * @param positions Current world positions of the vertices
   * @param normals Current world normals of the vertices
   * @param lengths Fur length of every vertex (world units), 0 where there is
   * no fur
   */
  void Update(float time_delta, const std::vector<glm::vec3>& positions,
              const std::vector<glm::vec3>& normals,
              const std::vector<float>& lengths,
              const Environment& environment);
  /**
   * Pushes the hairs around a point at the next update (e.g. where the bear hit
   * a rock)
   * @param velocity Direction and speed of the push (world units / s)
   */
  void AddImpulse(glm::vec3 position, glm::vec3 velocity, float radius);
  /**
   * Bend of every guide hair (world space, in fur lengths)
   */
  const std::vector<glm::vec3>& GetOffsets() const { return offsets_; }

 private:
  struct Impulse {
    glm::vec3 position;
    glm::vec3 velocity;
    float radius;
  };

  /**
   * Update of the hairs in [begin, end) (on one of the threads)
   */
  void UpdateRange(std::size_t begin, std::size_t end, float time_delta,
                   int steps, float step, glm::vec3 down,
                   const std::vector<glm::vec3>& positions,
                   const std::vector<glm::vec3>& normals,
                   const std::vector<float>& lengths,
                   const Environment& environment);

  std::vector<glm::vec3> previous_positions_;
  std::vector<glm::vec3> vertex_velocities_;
  std::vector<glm::vec3> offsets_;
  std::vector<glm::vec3> offset_velocities_;
  std::vector<Impulse> impulses_;
};

/**
 * Root of a rendered strand on a triangle of the skin. The layout matches the
 * shader storage buffer of bear_fur.vert (std430).
 */
struct Strand {
  std::uint32_t vertices[3];  // the vertices of the triangle
  std::uint32_t seed;         // random number for the variations of the strand
  // weights of the first two vertices (the third one has the rest)
  float barycentric[2];
  // the strand is a bit shorter or longer than the fur of the triangle
  float length_scale;
  float shade;  // brightness variation
};

/**
 * Places strands on the triangles with fur, more on larger triangles and where
 * the fur is longer. The strands are in random order, so the first n strands
 * are a sparser fur on the whole body (level of detail).
 * @param colors Vertex colors, alpha is the fur length
 * @param triangles 3 vertex indices per triangle
 */
std::vector<Strand> GenerateStrands(const std::vector<glm::vec3>& positions,
                                    const std::vector<glm::vec4>& colors,
                                    const std::vector<unsigned int>& triangles,
                                    std::size_t count, std::uint32_t seed);

/**
 * Direction the fur is combed in at every vertex (tangent to the surface):
 * backwards and down, like an animal's fur
 * @param forward Front of the model
 */
std::vector<glm::vec3> CombDirections(const std::vector<glm::vec3>& normals,
                                      glm::vec3 forward, glm::vec3 up);
}  // namespace fur
}  // namespace bibo

#endif  // BIBO_SCENE_FUR_HPP_
