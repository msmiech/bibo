#include "Quadruped.hpp"

#include <algorithm>
#include <cmath>

#include "../Util/Math.hpp"
#include "Limb.hpp"

namespace bibo::scene {

using math::kForward;
using math::kLeft;
using math::kUp;

namespace {
// How far the jaw opens (radians)
const float kJawAngle = 0.55f;
// A closed eye is this much flatter than an open one
const float kClosedEye = 0.93f;

glm::vec3 Mirrored(glm::vec3 joint, bool left) {
  return left ? joint : joint * glm::vec3(-1.0f, 1.0f, 1.0f);
}

glm::mat3 Turn(float angle, glm::vec3 axis) {
  return glm::mat3_cast(glm::angleAxis(angle, axis));
}
}  // namespace

std::vector<glm::vec3> QuadrupedSkeleton::Joints() const {
  using Parts = QuadrupedParts;
  std::vector<glm::vec3> joints(Parts::kPartCount);
  joints[Parts::kBody] = hips;
  joints[Parts::kChest] = chest;
  joints[Parts::kHead] = neck;
  joints[Parts::kJaw] = jaw;
  joints[Parts::kEyeLeft] = eye;
  joints[Parts::kEyeRight] = Mirrored(eye, false);
  joints[Parts::kEarLeft] = ear;
  joints[Parts::kEarRight] = Mirrored(ear, false);
  joints[Parts::kTail] = tail[0];
  joints[Parts::kTailMiddle] = tail[1];
  joints[Parts::kTailTip] = tail[2];
  for (int leg = 0; leg < Parts::kLegCount; ++leg) {
    bool front = leg < 2, left = leg % 2 == 0;
    joints[Parts::Upper(leg)] = Mirrored(front ? shoulder : hip, left);
    joints[Parts::Lower(leg)] = Mirrored(front ? elbow : knee, left);
    joints[Parts::Paw(leg)] = Mirrored(front ? wrist : ankle, left);
  }
  return joints;
}

std::array<glm::vec3, QuadrupedParts::kLegCount> QuadrupedSkeleton::Feet()
    const {
  glm::vec3 front(wrist.x, 0.0f, wrist.z), hind(ankle.x, 0.0f, ankle.z);
  return {front, Mirrored(front, false), hind, Mirrored(hind, false)};
}

void PlaceFeet(QuadrupedPose& pose, const Footwork& feet) {
  for (int leg = 0; leg < Footwork::kFeet; ++leg) {
    pose.legs[leg].foot = feet.GetFoot(leg);
    // The toes push off last, then they are lifted to land on the heel
    float swing = std::max(feet.GetSwing(leg), 0.0f);
    pose.legs[leg].toes_down =
        0.8f * std::sin(math::kPi * swing) * (1.0f - 1.35f * swing);
  }
}

std::vector<glm::mat4> SolveQuadruped(const QuadrupedSkeleton& skeleton,
                                      const QuadrupedPose& pose) {
  using Parts = QuadrupedParts;
  const std::vector<glm::vec3> joints = skeleton.Joints();
  const float scale = pose.scale;
  std::vector<glm::mat4> parts(Parts::kPartCount, glm::mat4(1.0f));
  auto place = [&](int part, glm::vec3 position, const glm::mat3& rotation,
                   glm::vec3 stretch = glm::vec3(1.0f)) {
    parts[part] = glm::mat4(glm::vec4(rotation[0] * (scale * stretch.x), 0.0f),
                            glm::vec4(rotation[1] * (scale * stretch.y), 0.0f),
                            glm::vec4(rotation[2] * (scale * stretch.z), 0.0f),
                            glm::vec4(position, 1.0f));
  };
  // Where the joint of a part is on the part it hangs on
  auto joint_on = [&](int part, int parent, glm::vec3 parent_position,
                      const glm::mat3& parent_rotation) {
    return parent_position +
           parent_rotation * ((joints[part] - joints[parent]) * scale);
  };

  // The body
  const glm::mat3 frame = glm::mat3_cast(pose.rotation);
  const glm::vec3 hips_position =
      pose.position + frame * ((skeleton.hips + pose.shift) * scale);
  const glm::mat3 hips = frame * Turn(pose.sway, kUp) *
                         Turn(-pose.pitch, kLeft) * Turn(pose.roll, kForward);
  const glm::vec3 chest_position =
      joint_on(Parts::kChest, Parts::kBody, hips_position, hips);
  const glm::mat3 chest = hips * Turn(pose.bend, kUp) * Turn(pose.arch, kLeft);
  place(Parts::kBody, hips_position, hips);
  place(Parts::kChest, chest_position, chest,
        glm::vec3(1.0f + pose.breath, 1.0f + pose.breath, 1.0f));

  // The head
  const glm::vec3 neck =
      joint_on(Parts::kHead, Parts::kChest, chest_position, chest);
  const glm::mat3 head = frame * Turn(pose.head_yaw, kUp) *
                         Turn(-pose.head_pitch, kLeft) *
                         Turn(pose.head_roll, kForward);
  place(Parts::kHead, neck, head);
  place(Parts::kJaw, joint_on(Parts::kJaw, Parts::kHead, neck, head),
        head * Turn(kJawAngle * pose.mouth, kLeft));
  for (int side = 0; side < 2; ++side) {
    float sign = side == 0 ? 1.0f : -1.0f;
    int eye = Parts::kEyeLeft + side, ear = Parts::kEarLeft + side;
    place(eye, joint_on(eye, Parts::kHead, neck, head), head,
          glm::vec3(1.0f, 1.0f - kClosedEye * pose.blink, 1.0f));
    place(ear, joint_on(ear, Parts::kHead, neck, head),
          head * Turn(sign * pose.ears[side].out, kUp) *
              Turn(-pose.ears[side].back, kLeft));
  }

  // The tail: every piece hangs on the one before it
  glm::vec3 tail_position =
      joint_on(Parts::kTail, Parts::kBody, hips_position, hips);
  glm::mat3 tail = frame;
  for (int i = 0; i < 3; ++i) {
    int part = Parts::kTail + i;
    if (i > 0) {
      tail_position = joint_on(part, part - 1, tail_position, tail);
    }
    tail = tail * Turn(pose.tail[i].yaw, kUp) * Turn(pose.tail[i].lift, kLeft);
    place(part, tail_position, tail);
  }

  // The legs
  for (int leg = 0; leg < Parts::kLegCount; ++leg) {
    const QuadrupedPose::Leg& wanted = pose.legs[leg];
    const bool front = leg < 2;
    const float side = leg % 2 == 0 ? 1.0f : -1.0f;
    const int parent = front ? Parts::kChest : Parts::kBody;
    const glm::vec3 parent_position = front ? chest_position : hips_position;
    const glm::mat3& parent_rotation = front ? chest : hips;
    const int upper = Parts::Upper(leg), lower = Parts::Lower(leg),
              paw = Parts::Paw(leg);
    glm::vec3 root = joint_on(upper, parent, parent_position, parent_rotation);

    // Where the wrist (or the ankle) should be: above the foot on the ground,
    // or where the free paw reaches to
    const glm::mat3 standing = frame * Turn(wanted.toes_down, kLeft);
    const int holder = wanted.to_head ? Parts::kHead : parent;
    const glm::vec3 holder_position = wanted.to_head ? neck : parent_position;
    const glm::mat3& holder_rotation = wanted.to_head ? head : parent_rotation;
    const glm::mat3 reaching = holder_rotation *
                               Turn(-side * wanted.reach_turn, kUp) *
                               Turn(-wanted.reach_pitch, kLeft);
    glm::vec3 above = wanted.foot + frame * (kUp * (joints[paw].y * scale));
    glm::vec3 reach =
        holder_position +
        holder_rotation * ((wanted.reach - joints[holder]) * scale);
    glm::vec3 target = glm::mix(above, reach, wanted.free);
    glm::mat3 paw_rotation = glm::mat3_cast(glm::slerp(
        glm::quat_cast(standing), glm::quat_cast(reaching), wanted.free));

    // Elbows point back (down when it sits up), knees forward, both a bit out
    const glm::vec3 pole = front ? glm::vec3(0.3f * side, -0.1f, -1.0f)
                                 : glm::vec3(0.35f * side, 0.2f, 1.0f);
    const glm::vec3 turned_pole = (front ? chest : frame) * pole;
    LimbPose limb = SolveLimb({joints[upper], joints[lower], joints[paw], pole},
                              scale, root, target, turned_pole);
    place(upper, root, limb.upper);
    place(lower, limb.middle, limb.lower);
    place(paw, limb.end, paw_rotation);
  }
  return parts;
}

}  // namespace bibo::scene
