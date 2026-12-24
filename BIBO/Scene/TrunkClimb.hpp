#ifndef BIBO_SCENE_TRUNKCLIMB_HPP_
#define BIBO_SCENE_TRUNKCLIMB_HPP_
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace bibo {
namespace scene {
/**
 * The trunk of a tree that an animal can climb
 */
struct Trunk {
  glm::vec3 base = glm::vec3(0.0f);  // its middle on the ground
  float radius = 0.3f;
  float height = 4.0f;  // how far up it can climb
};

/**
 * An animal that climbs a trunk: it runs up, clings to the bark on the side
 * away from the bear (it moves around the trunk when the bear walks around the
 * tree) and comes down again, head first, when it is told to. Only the
 * movement.
 */
class TrunkClimb {
 public:
  struct Speeds {
    float up = 5.0f, down = 1.8f;  // along the trunk
    float around = 1.6f;           // around it (world units per second)
  };

  /**
   * @param from Where it jumps onto the trunk from
   */
  void Start(const Trunk& trunk, glm::vec3 from, float height);
  /**
   * @param threat What it hides from (the bear)
   * @param descend It comes down
   */
  void Update(float time_delta, glm::vec3 threat, bool descend,
              const Speeds& speeds);

  /**
   * On the bark
   */
  glm::vec3 GetPosition() const;
  /**
   * +z of the animal goes up the trunk (down, when it comes down), +y away from
   * the bark
   */
  glm::quat GetRotation() const;
  /**
   * The point of the bark closest to a point (for its feet)
   */
  glm::vec3 OntoBark(glm::vec3 point) const;
  const Trunk& GetTrunk() const { return trunk_; }
  float GetHeight() const { return height_; }
  bool IsAtTop() const { return height_ > top_ - 0.05f; }
  /**
   * It came down and is back at the foot of the tree
   */
  bool IsDown() const { return descending_ && height_ <= 0.0f; }

 private:
  Trunk trunk_;
  float angle_ = 0.0f;    // around the trunk
  float height_ = 0.0f;   // above its foot
  float top_ = 2.5f;      // how far it climbs
  float heading_ = 0.0f;  // 0: up the trunk, pi: down
  bool descending_ = false;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_TRUNKCLIMB_HPP_
