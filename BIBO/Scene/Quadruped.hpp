#ifndef BIBO_SCENE_QUADRUPED_HPP_
#define BIBO_SCENE_QUADRUPED_HPP_
#include <array>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>

#include "Footwork.hpp"

namespace bibo {
namespace scene {
/**
 * The parts of the animals on four legs (the squirrel, the badger, the
 * raccoon): a back that bends in the middle, a head with a jaw, eyes and ears,
 * a tail in three pieces and legs with knees and ankles
 */
struct QuadrupedParts {
  enum Part {
    kBody = 0,  // the hips with the rear half of the body
    kChest,
    kHead,
    kJaw,
    kEyeLeft,
    kEyeRight,
    kEarLeft,
    kEarRight,
    kTail,  // its root
    kTailMiddle,
    kTailTip,
    // The upper halves of the legs, down to the elbow or the knee
    kFrontLeft,
    kFrontRight,
    kHindLeft,
    kHindRight,
    // The lower halves, down to the wrist or the ankle
    kFrontLeftLower,
    kFrontRightLower,
    kHindLeftLower,
    kHindRightLower,
    kFrontLeftPaw,
    kFrontRightPaw,
    kHindLeftPaw,
    kHindRightPaw,
    kPartCount
  };
  static constexpr int kLegCount = 4;
  /**
   * @param leg 0 to 3: front left, front right, hind left, hind right
   */
  static constexpr int Upper(int leg) { return kFrontLeft + leg; }
  static constexpr int Lower(int leg) { return kFrontLeftLower + leg; }
  static constexpr int Paw(int leg) { return kFrontLeftPaw + leg; }
};

/**
 * Where the joints are when the animal stands on all fours (space of the model:
 * +Z forward, +Y up, +X left, the origin on the ground under the body). Of what
 * exists twice the left one, the right one is mirrored.
 */
struct QuadrupedSkeleton {
  glm::vec3 hips;   // the body turns around them when it sits up
  glm::vec3 chest;  // the middle of the back
  glm::vec3 neck, jaw, eye, ear;
  std::array<glm::vec3, 3> tail;
  glm::vec3 shoulder, elbow, wrist;
  glm::vec3 hip, knee, ankle;

  /**
   * Of all parts, indexed by QuadrupedParts::Part (FurryModel::joints)
   */
  std::vector<glm::vec3> Joints() const;
  /**
   * Where the feet are on the ground (order of the legs)
   */
  std::array<glm::vec3, QuadrupedParts::kLegCount> Feet() const;
};

/**
 * How an animal on four legs holds itself. Lengths are in units of the model,
 * angles in radians.
 */
struct QuadrupedPose {
  // Where it stands and how it is turned (world space), size of the model
  glm::vec3 position = glm::vec3(0.0f);
  glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
  float scale = 1.0f;

  glm::vec3 shift = glm::vec3(0.0f);  // of the hips
  float pitch = 0.0f;                 // the front goes up around the hips
  float roll = 0.0f;                  // to its right side
  float sway = 0.0f;                  // the hips turn to the left
  float arch = 0.0f;    // the back is rounded, the chest goes down
  float bend = 0.0f;    // the chest turns to the left (in a curve)
  float breath = 0.0f;  // how much wider the chest is

  // Of the head, not turned with the body: to the left, up, tilted
  float head_yaw = 0.0f, head_pitch = 0.0f, head_roll = 0.0f;
  float mouth = 0.0f;  // 0 closed to 1 open
  float blink = 0.0f;  // 0 open to 1 closed eyes

  struct Ear {
    float back = 0.0f;  // laid back
    float out = 0.0f;   // turned to its side
  };
  std::array<Ear, 2> ears;

  // Every piece of the tail against the one before it (the root: not turned
  // with the body): up (or over the back), to the left
  struct TailJoint {
    float lift = 0.0f, yaw = 0.0f;
  };
  std::array<TailJoint, 3> tail;

  struct Leg {
    // The point under the wrist or the ankle where the paw stands (world space)
    glm::vec3 foot = glm::vec3(0.0f);
    float toes_down = 0.0f;  // the paw is tilted while it is lifted
    // 0: it stands there. 1: the paw is free and at a place that moves with the
    // chest (front) or the hips (hind), or with the head, in the space of the
    // model.
    float free = 0.0f;
    glm::vec3 reach = glm::vec3(0.0f);
    bool to_head = false;
    float reach_pitch = 0.0f;  // of the free paw, up
    float reach_turn = 0.0f;   // ... turned towards the other paw
  };
  std::array<Leg, QuadrupedParts::kLegCount> legs;
};

/**
 * The feet of a pose where the steps of the animal put them
 */
void PlaceFeet(QuadrupedPose& pose, const Footwork& feet);

/**
 * The model matrices of the parts (with the scale) in a pose: the legs bend so
 * that the paws are where they should be, as far as they reach
 */
std::vector<glm::mat4> SolveQuadruped(const QuadrupedSkeleton& skeleton,
                                      const QuadrupedPose& pose);
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_QUADRUPED_HPP_
