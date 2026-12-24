#include "CreatureMeshes.hpp"

#include <algorithm>
#include <cmath>

#include "../Util/Math.hpp"
#include "../World/MeshBuilder.hpp"

namespace bibo::scene {

using math::kPi;
using world::MeshBuilder;
using world::Rgb;
using world::VegetationMaterial;

namespace {

/**
 * Ellipsoid made of rings of latitude, the color may change with the direction
 * from the center
 */
template <typename ColorFunction>
void AddEllipsoid(MeshBuilder& builder, glm::vec3 center, glm::vec3 radii,
                  int longitude, int latitude, VegetationMaterial material,
                  ColorFunction color) {
  std::uint32_t first =
      static_cast<std::uint32_t>(builder.mesh.vertices.size());
  for (int i = 0; i <= latitude; ++i) {
    float polar = kPi * static_cast<float>(i) / static_cast<float>(latitude);
    for (int j = 0; j <= longitude; ++j) {
      float azimuth = 2.0f * kPi * static_cast<float>(j % longitude) /
                      static_cast<float>(longitude);
      glm::vec3 direction(std::sin(polar) * std::cos(azimuth), std::cos(polar),
                          std::sin(polar) * std::sin(azimuth));
      // darker underneath
      float occlusion = glm::mix(0.6f, 1.0f, 0.5f + 0.5f * direction.y);
      builder.Add(center + direction * radii, direction / radii,
                  glm::vec2(0.0f), color(direction), material, 0.0f, 0.0f,
                  occlusion);
    }
  }
  for (int i = 0; i < latitude; ++i) {
    for (int j = 0; j < longitude; ++j) {
      std::uint32_t a = first + i * (longitude + 1) + j;
      std::uint32_t b = a + longitude + 1;
      builder.Quad(a, b, b + 1, a + 1);
    }
  }
}

void AddEllipsoid(MeshBuilder& builder, glm::vec3 center, glm::vec3 radii,
                  int longitude, int latitude, VegetationMaterial material,
                  glm::vec3 color) {
  AddEllipsoid(builder, center, radii, longitude, latitude, material,
               [color](glm::vec3) { return color; });
}

// The salmon: half its height and width along its length (z from -0.5 at the
// tail to 0.5 at the snout)
float SalmonProfile(float z) {
  float u = std::clamp(z + 0.5f, 0.0f, 1.0f);
  float shape =
      std::pow(std::max(0.0f, std::sin(kPi * std::pow(u, 0.8f))), 0.6f);
  return u < 0.5f ? std::max(shape, 0.22f) : shape;
}
const float kSalmonHeight = 0.15f, kSalmonWidth = 0.09f;

glm::vec3 SalmonColor(glm::vec3 direction, float z) {
  // Dark blue back, pink sides with a silver line, white belly
  const glm::vec3 side = Rgb(238, 158, 142);
  if (direction.y < 0.0f) {
    return glm::mix(side, Rgb(242, 240, 236),
                    glm::smoothstep(0.1f, 0.6f, -direction.y));
  }
  glm::vec3 color = glm::mix(side, Rgb(58, 78, 98),
                             glm::smoothstep(0.25f, 0.7f, direction.y));
  color = glm::mix(
      color, Rgb(220, 214, 214),
      0.6f *
          (1.0f - glm::smoothstep(0.03f, 0.1f, std::abs(direction.y - 0.1f))));
  // Dark spots on the back, in rows that are shifted against each other
  float around = std::atan2(direction.y, std::abs(direction.x));
  glm::vec2 cell(z * 15.0f, around * 3.4f);
  cell.x += 0.5f * std::floor(cell.y);
  glm::vec2 offset = glm::fract(cell) - 0.5f;
  float spot = 1.0f - glm::smoothstep(0.17f, 0.33f, glm::length(offset));
  return glm::mix(color, Rgb(30, 38, 50),
                  0.75f * spot * glm::smoothstep(0.3f, 0.5f, direction.y));
}

/**
 * A stretch of the body of the salmon between two places along its length, with
 * the pink flesh where it is cut
 * @param shift Added to the positions (the tail has its origin at its joint)
 */
void AddSalmonPart(MeshBuilder& builder, float from, float to, bool cap_from,
                   bool cap_to, float shift) {
  const int sides = 40, rings = 28;
  std::uint32_t first =
      static_cast<std::uint32_t>(builder.mesh.vertices.size());
  for (int k = 0; k <= rings; ++k) {
    float z =
        glm::mix(from, to, static_cast<float>(k) / static_cast<float>(rings));
    float profile = SalmonProfile(z);
    // Slope of the profile for the normals
    float slope = (SalmonProfile(z + 0.01f) - SalmonProfile(z - 0.01f)) / 0.02f;
    for (int j = 0; j <= sides; ++j) {
      float angle = 2.0f * kPi * static_cast<float>(j % sides) /
                    static_cast<float>(sides);
      glm::vec3 direction(std::cos(angle), std::sin(angle), 0.0f);
      glm::vec3 position(direction.x * kSalmonWidth * profile,
                         direction.y * kSalmonHeight * profile, z + shift);
      glm::vec3 normal(direction.x / kSalmonWidth, direction.y / kSalmonHeight,
                       0.0f);
      normal = glm::normalize(normal) - glm::vec3(0.0f, 0.0f, slope * 0.6f);
      builder.Add(position, normal, glm::vec2(0.0f), SalmonColor(direction, z),
                  world::kVegetationGlossy, 0.0f, 0.0f,
                  glm::mix(0.75f, 1.0f, 0.5f + 0.5f * direction.y));
    }
  }
  for (int k = 0; k < rings; ++k) {
    for (int j = 0; j < sides; ++j) {
      std::uint32_t a = first + k * (sides + 1) + j;
      std::uint32_t b = a + sides + 1;
      builder.Quad(a, b, b + 1, a + 1);
    }
  }
  auto cap = [&](float z, float facing) {
    float profile = SalmonProfile(z);
    std::uint32_t middle = builder.Add(
        glm::vec3(0.0f, 0.0f, z + shift), glm::vec3(0.0f, 0.0f, facing),
        glm::vec2(0.0f), Rgb(246, 128, 92), world::kVegetationPlain, 0.0f, 0.0f,
        0.9f);
    std::uint32_t ring[sides];
    for (int j = 0; j < sides; ++j) {
      float angle =
          2.0f * kPi * static_cast<float>(j) / static_cast<float>(sides);
      ring[j] = builder.Add(
          glm::vec3(std::cos(angle) * kSalmonWidth * profile,
                    std::sin(angle) * kSalmonHeight * profile, z + shift),
          glm::vec3(0.0f, 0.0f, facing), glm::vec2(0.0f), Rgb(236, 112, 80),
          world::kVegetationPlain, 0.0f, 0.0f, 0.9f);
    }
    for (int j = 0; j < sides; ++j) {
      builder.Triangle(middle, ring[j], ring[(j + 1) % sides]);
    }
  };
  if (cap_from) {
    cap(from, -1.0f);
  }
  if (cap_to) {
    cap(to, 1.0f);
  }
}

/**
 * A fin: flat triangles, seen from both sides
 */
void AddFin(MeshBuilder& builder, std::initializer_list<glm::vec3> points,
            glm::vec3 color) {
  std::vector<std::uint32_t> indices;
  for (glm::vec3 point : points) {
    indices.push_back(builder.Add(point, glm::vec3(1.0f, 0.0f, 0.0f),
                                  glm::vec2(0.0f), color,
                                  world::kVegetationGlossy, 0.0f, 0.0f, 1.0f));
  }
  for (std::size_t i = 1; i + 1 < indices.size(); ++i) {
    builder.Triangle(indices[0], indices[i], indices[i + 1]);
  }
}

/**
 * Exclamation mark: a stroke that gets thinner towards the bottom and a dot
 * under it, glowing
 */
world::VegetationMesh BuildQuestMarker(glm::vec3 color) {
  MeshBuilder builder;
  const glm::vec3 stroke_center(0.0f, 0.63f, 0.0f),
      stroke_radii(0.12f, 0.37f, 0.12f);
  std::uint32_t first =
      static_cast<std::uint32_t>(builder.mesh.vertices.size());
  const int longitude = 16, latitude = 14;
  for (int i = 0; i <= latitude; ++i) {
    float polar = kPi * static_cast<float>(i) / static_cast<float>(latitude);
    for (int j = 0; j <= longitude; ++j) {
      float azimuth = 2.0f * kPi * static_cast<float>(j % longitude) /
                      static_cast<float>(longitude);
      glm::vec3 direction(std::sin(polar) * std::cos(azimuth), std::cos(polar),
                          std::sin(polar) * std::sin(azimuth));
      float taper = glm::mix(0.45f, 1.0f, 0.5f + 0.5f * direction.y);
      glm::vec3 radii = stroke_radii * glm::vec3(taper, 1.0f, taper);
      builder.Add(stroke_center + direction * radii, direction / radii,
                  glm::vec2(0.0f), color, world::kVegetationGlow, 0.0f, 0.0f,
                  1.0f);
    }
  }
  for (int i = 0; i < latitude; ++i) {
    for (int j = 0; j < longitude; ++j) {
      std::uint32_t a = first + i * (longitude + 1) + j;
      std::uint32_t b = a + longitude + 1;
      builder.Quad(a, b, b + 1, a + 1);
    }
  }
  AddEllipsoid(builder, glm::vec3(0.0f, 0.1f, 0.0f), glm::vec3(0.1f), 12, 8,
               world::kVegetationGlow, color);
  return builder.Finish();
}

world::VegetationMesh BuildSalmonHead() {
  MeshBuilder builder;
  AddSalmonPart(builder, kSalmonHeadJoint, 0.5f, true, false, 0.0f);
  // Big round eyes
  const float eye_z = 0.38f;
  float profile = SalmonProfile(eye_z);
  for (float side : {1.0f, -1.0f}) {
    glm::vec3 eye(side * kSalmonWidth * profile * 0.8f,
                  kSalmonHeight * profile * 0.22f, eye_z);
    AddEllipsoid(builder, eye, glm::vec3(0.012f, 0.03f, 0.03f), 10, 6,
                 world::kVegetationPlain, Rgb(250, 250, 245));
    AddEllipsoid(builder, eye + glm::vec3(side * 0.01f, 0.003f, 0.004f),
                 glm::vec3(0.008f, 0.019f, 0.019f), 8, 5,
                 world::kVegetationGlossy, Rgb(15, 15, 20));
  }
  for (float side : {1.0f, -1.0f}) {
    // The edge of the gill cover
    const float gill_z = 0.245f;
    const float gill = SalmonProfile(gill_z);
    AddEllipsoid(builder,
                 glm::vec3(side * kSalmonWidth * gill * 0.93f, -0.012f, gill_z),
                 glm::vec3(0.01f, 0.062f, 0.012f), 8, 8,
                 world::kVegetationGlossy, Rgb(196, 112, 104));
  }
  // The mouth: the lower jaw of a salmon hooks up in front of the upper one
  AddEllipsoid(builder, glm::vec3(0.0f, -0.024f, 0.445f),
               glm::vec3(0.03f, 0.014f, 0.062f), 12, 8,
               world::kVegetationGlossy, Rgb(214, 196, 188));
  AddEllipsoid(builder, glm::vec3(0.0f, -0.01f, 0.5f),
               glm::vec3(0.012f, 0.018f, 0.011f), 8, 6,
               world::kVegetationGlossy, Rgb(206, 176, 164));
  AddEllipsoid(builder, glm::vec3(0.0f, -0.009f, 0.455f),
               glm::vec3(0.033f, 0.004f, 0.045f), 10, 6,
               world::kVegetationPlain, Rgb(70, 32, 34));
  return builder.Finish();
}

/**
 * Skin around a joint, just under the surface of the parts it connects: it
 * fills the gap that opens between them when the fish bends
 */
world::VegetationMesh BuildSalmonJoint(float z) {
  MeshBuilder builder;
  const float profile = 0.985f * SalmonProfile(z);
  AddEllipsoid(builder, glm::vec3(0.0f),
               glm::vec3(kSalmonWidth * profile, kSalmonHeight * profile,
                         kSalmonWidth * profile),
               28, 16, world::kVegetationGlossy, [z](glm::vec3 direction) {
                 glm::vec2 around(direction.x, direction.y);
                 float length = glm::length(around);
                 return SalmonColor(
                     glm::vec3(length > 1e-3f ? around / length : around, 0.0f),
                     z);
               });
  return builder.Finish();
}

world::VegetationMesh BuildSalmonBody() {
  MeshBuilder builder;
  AddSalmonPart(builder, kSalmonTailJoint, kSalmonHeadJoint, true, true, 0.0f);
  float top = kSalmonHeight * SalmonProfile(0.03f) * 0.95f;
  AddFin(builder,
         {glm::vec3(0.0f, top, -0.08f), glm::vec3(0.0f, top + 0.085f, -0.04f),
          glm::vec3(0.0f, top + 0.02f, 0.12f)},
         Rgb(62, 82, 104));
  // The fins at its sides behind the head, spread, and the ones at the belly
  const glm::vec3 fin = Rgb(176, 128, 126);
  for (float side : {1.0f, -1.0f}) {
    AddFin(builder,
           {glm::vec3(side * 0.07f, -0.055f, 0.175f),
            glm::vec3(side * 0.165f, -0.105f, 0.1f),
            glm::vec3(side * 0.155f, -0.115f, 0.06f),
            glm::vec3(side * 0.072f, -0.065f, 0.125f)},
           fin);
    AddFin(builder,
           {glm::vec3(side * 0.035f, -0.13f, -0.02f),
            glm::vec3(side * 0.085f, -0.185f, -0.075f),
            glm::vec3(side * 0.07f, -0.18f, -0.095f),
            glm::vec3(side * 0.03f, -0.125f, -0.07f)},
           fin);
  }
  return builder.Finish();
}

world::VegetationMesh BuildSalmonTail() {
  MeshBuilder builder;
  const float shift = -kSalmonTailJoint;
  AddSalmonPart(builder, -0.47f, kSalmonTailJoint, false, true, shift);
  // Forked tail fin
  AddFin(builder,
         {glm::vec3(0.0f, 0.0f, -0.43f + shift),
          glm::vec3(0.0f, 0.15f, -0.6f + shift),
          glm::vec3(0.0f, 0.02f, -0.53f + shift),
          glm::vec3(0.0f, -0.02f, -0.53f + shift),
          glm::vec3(0.0f, -0.15f, -0.6f + shift)},
         Rgb(70, 88, 110));
  // The small fat fin on its back and the one under the tail
  AddFin(builder,
         {glm::vec3(0.0f, 0.075f, -0.27f + shift),
          glm::vec3(0.0f, 0.118f, -0.325f + shift),
          glm::vec3(0.0f, 0.066f, -0.31f + shift)},
         Rgb(62, 82, 104));
  AddFin(builder,
         {glm::vec3(0.0f, -0.09f, -0.22f + shift),
          glm::vec3(0.0f, -0.165f, -0.3f + shift),
          glm::vec3(0.0f, -0.145f, -0.325f + shift),
          glm::vec3(0.0f, -0.06f, -0.31f + shift)},
         Rgb(176, 128, 126));
  return builder.Finish();
}

// The seagull: white, a gray back and gray wings with black tips
const glm::vec3 kGullWhite = Rgb(244, 244, 240);
const glm::vec3 kGullGray = Rgb(118, 130, 146);
const glm::vec3 kGullBlack = Rgb(28, 28, 32);

const glm::vec3 kGullYellow = Rgb(240, 190, 48);
const glm::vec3 kGullSkin = Rgb(232, 170, 128);

world::VegetationMesh BuildSeagullBody() {
  MeshBuilder builder;
  // The gray back between the wings, slimmer towards the tail
  AddEllipsoid(builder, glm::vec3(0.0f, 0.0f, 0.01f),
               glm::vec3(0.077f, 0.076f, 0.19f), 20, 14,
               world::kVegetationPlain, [](glm::vec3 direction) {
                 return glm::mix(kGullWhite, kGullGray,
                                 glm::smoothstep(0.35f, 0.7f, direction.y) *
                                     glm::smoothstep(0.75f, 0.2f, direction.z));
               });
  AddEllipsoid(builder, glm::vec3(0.0f, 0.006f, -0.14f),
               glm::vec3(0.05f, 0.045f, 0.12f), 14, 10, world::kVegetationPlain,
               kGullWhite);
  // The breast rises to the neck
  AddEllipsoid(builder, glm::vec3(0.0f, 0.03f, 0.115f),
               glm::vec3(0.056f, 0.062f, 0.075f), 14, 10,
               world::kVegetationPlain, kGullWhite);
  // The fan of the tail: feathers next to each other
  for (int i = -3; i <= 3; ++i) {
    float angle = 0.1f * static_cast<float>(i);
    float length = 0.095f - 0.0035f * static_cast<float>(i * i);
    AddEllipsoid(builder,
                 glm::vec3(std::sin(angle) * 0.15f,
                           0.012f + 0.0015f * static_cast<float>(i % 2),
                           -0.2f - 0.055f * std::cos(angle)),
                 glm::vec3(0.0135f, 0.0045f, length), 8, 6,
                 world::kVegetationPlain,
                 kGullWhite * (i % 2 == 0 ? 1.0f : 0.93f));
  }
  return builder.Finish();
}

world::VegetationMesh BuildSeagullHead() {
  MeshBuilder builder;
  // The neck, which comes out of the body, and the head
  AddEllipsoid(builder, glm::vec3(0.0f, 0.004f, 0.015f),
               glm::vec3(0.043f, 0.05f, 0.05f), 14, 10, world::kVegetationPlain,
               kGullWhite);
  AddEllipsoid(builder, glm::vec3(0.0f, 0.043f, 0.055f),
               glm::vec3(0.043f, 0.044f, 0.057f), 16, 12,
               world::kVegetationPlain, kGullWhite);
  // The upper half of the beak with its hooked tip
  AddEllipsoid(builder, glm::vec3(0.0f, 0.04f, 0.122f),
               glm::vec3(0.0115f, 0.0115f, 0.048f), 10, 8,
               world::kVegetationPlain, kGullYellow);
  AddEllipsoid(builder, glm::vec3(0.0f, 0.033f, 0.164f),
               glm::vec3(0.0075f, 0.0125f, 0.0095f), 8, 6,
               world::kVegetationPlain, kGullYellow * 0.92f);
  for (float side : {1.0f, -1.0f}) {
    // The nostrils, and pale eyes with a red ring
    AddEllipsoid(builder, glm::vec3(side * 0.0095f, 0.043f, 0.125f),
                 glm::vec3(0.0025f, 0.002f, 0.008f), 6, 4,
                 world::kVegetationPlain, Rgb(120, 86, 30));
    AddEllipsoid(builder, glm::vec3(side * 0.0365f, 0.055f, 0.073f),
                 glm::vec3(0.0055f, 0.0115f, 0.0115f), 10, 6,
                 world::kVegetationPlain, Rgb(206, 84, 44));
    AddEllipsoid(builder, glm::vec3(side * 0.0378f, 0.055f, 0.0735f),
                 glm::vec3(0.0058f, 0.0095f, 0.0095f), 10, 6,
                 world::kVegetationGlossy, Rgb(236, 216, 130));
    AddEllipsoid(builder, glm::vec3(side * 0.0405f, 0.055f, 0.0745f),
                 glm::vec3(0.0045f, 0.0058f, 0.0058f), 8, 5,
                 world::kVegetationGlossy, Rgb(12, 11, 10));
  }
  return builder.Finish();
}

world::VegetationMesh BuildSeagullBeak() {
  MeshBuilder builder;
  // With the red spot that the chicks peck at
  AddEllipsoid(builder, glm::vec3(0.0f, 0.0f, 0.031f),
               glm::vec3(0.0095f, 0.0075f, 0.041f), 10, 8,
               world::kVegetationPlain, kGullYellow * 0.96f);
  AddEllipsoid(builder, glm::vec3(0.0f, -0.0035f, 0.056f),
               glm::vec3(0.0085f, 0.0065f, 0.0095f), 8, 6,
               world::kVegetationPlain, Rgb(222, 60, 34));
  return builder.Finish();
}

world::VegetationMesh BuildSeagullFoldedWings() {
  MeshBuilder builder;
  // They lie on the sides of the back: gray with a white edge, the black tips
  // with white spots cross over the tail
  for (float side : {1.0f, -1.0f}) {
    AddEllipsoid(builder, glm::vec3(side * 0.058f, 0.03f, -0.045f),
                 glm::vec3(0.028f, 0.058f, 0.18f), 14, 14,
                 world::kVegetationPlain, [](glm::vec3 direction) {
                   float edge = glm::smoothstep(-0.5f, -0.62f, direction.y) +
                                glm::smoothstep(-0.8f, -0.88f, direction.z);
                   return glm::mix(kGullGray, kGullWhite, std::min(edge, 1.0f));
                 });
    for (int feather = 0; feather < 3; ++feather) {
      const float f = static_cast<float>(feather);
      const glm::vec3 center(side * (0.034f - 0.006f * f), 0.03f + 0.007f * f,
                             -0.2f - 0.028f * f);
      AddEllipsoid(builder, center, glm::vec3(0.009f, 0.013f, 0.085f), 8, 10,
                   world::kVegetationPlain, [](glm::vec3 direction) {
                     return direction.z < -0.86f ? kGullWhite : kGullBlack;
                   });
    }
  }
  return builder.Finish();
}

world::VegetationMesh BuildSeagullLeg() {
  MeshBuilder builder;
  const float ground = -kSeagullStandHeight - kSeagullHip.y;
  // White down at the thigh, a thin leg with a knobbly joint
  AddEllipsoid(builder, glm::vec3(0.0f, -0.018f, 0.0f),
               glm::vec3(0.018f, 0.032f, 0.022f), 10, 8,
               world::kVegetationPlain, kGullWhite);
  AddEllipsoid(builder, glm::vec3(0.0f, 0.5f * (ground - 0.03f), 0.0f),
               glm::vec3(0.0058f, 0.5f * (-ground - 0.03f), 0.0065f), 8, 6,
               world::kVegetationPlain, kGullSkin);
  AddEllipsoid(builder, glm::vec3(0.0f, -0.06f, -0.001f), glm::vec3(0.0085f), 8,
               6, world::kVegetationPlain, kGullSkin * 0.92f);
  // The foot: three toes with webs between them and a small one behind
  AddEllipsoid(builder, glm::vec3(0.0f, ground + 0.004f, 0.026f),
               glm::vec3(0.023f, 0.003f, 0.028f), 12, 4,
               world::kVegetationPlain, kGullSkin * 0.9f);
  for (int toe = -1; toe <= 1; ++toe) {
    const float angle = 0.5f * static_cast<float>(toe);
    for (float along : {0.012f, 0.027f, 0.042f}) {
      AddEllipsoid(builder,
                   glm::vec3(std::sin(angle) * along, ground + 0.0055f,
                             std::cos(angle) * along),
                   glm::vec3(0.0055f, 0.0055f, 0.0105f), 6, 4,
                   world::kVegetationPlain, kGullSkin);
    }
    AddEllipsoid(builder,
                 glm::vec3(std::sin(angle) * 0.054f, ground + 0.004f,
                           std::cos(angle) * 0.054f),
                 glm::vec3(0.0028f, 0.003f, 0.006f), 6, 4,
                 world::kVegetationPlain, kGullBlack);
  }
  AddEllipsoid(builder, glm::vec3(0.0f, ground + 0.007f, -0.009f),
               glm::vec3(0.004f, 0.004f, 0.009f), 6, 4, world::kVegetationPlain,
               kGullSkin);
  return builder.Finish();
}

/**
 * A part of a spread wing: a thin, rounded surface from its joint (the origin)
 * along x (the left wing along +x), gray on top and white underneath with a
 * white rear edge
 * @param taper How narrow the tip is compared with the root (1: as wide)
 * @param sweep How far back the tip is
 * @param black_from From this part of its length on the tip is black (above 1:
 * none)
 */
world::VegetationMesh BuildSeagullWing(float side, float length, float chord,
                                       float taper, float sweep,
                                       float black_from) {
  MeshBuilder builder;
  const int stations = 40, around = 12;
  const float feathers = 9.0f;  // the ends of the feathers at the rear edge
  std::uint32_t first =
      static_cast<std::uint32_t>(builder.mesh.vertices.size());
  for (int i = 0; i <= stations; ++i) {
    float s = static_cast<float>(i) / static_cast<float>(stations);
    // Rounded at the joint and at the tip
    float width = chord * glm::mix(1.0f, taper, std::pow(s, 1.5f)) *
                  std::pow(std::max(0.0f, std::sin(kPi * s)), 0.35f);
    float thickness = 0.085f * width + 0.001f;
    // The front edge is straight (swept back), the rear edge follows the width
    const float front = 0.07f - sweep * s * s;
    const float notch = std::abs(std::sin(kPi * feathers * s));
    width *= 0.93f + 0.07f * std::pow(notch, 0.5f);
    float middle = front - 0.5f * width;
    for (int j = 0; j <= around; ++j) {
      float angle = 2.0f * kPi * static_cast<float>(j % around) /
                    static_cast<float>(around);
      glm::vec3 position(side * length * s, thickness * std::sin(angle),
                         middle + 0.5f * width * std::cos(angle));
      glm::vec3 normal(0.0f, std::sin(angle) / thickness,
                       std::cos(angle) / std::max(0.5f * width, 1e-3f));
      bool top = std::sin(angle) > 0.0f;
      glm::vec3 color = top ? kGullGray : kGullWhite;
      if (std::cos(angle) < -0.75f) {
        color = kGullWhite;  // the rear edge
      } else if (top) {
        // The feathers lie on each other
        color *= 0.9f + 0.1f * std::pow(notch, 0.3f);
      }
      if (s > black_from) {
        // Black tip with a white spot at the very end
        color =
            s > 0.93f
                ? kGullWhite
                : glm::mix(color, kGullBlack,
                           glm::smoothstep(black_from, black_from + 0.12f, s));
      }
      builder.Add(position, normal, glm::vec2(0.0f), color,
                  world::kVegetationPlain, 0.0f, 0.0f, top ? 1.0f : 0.8f);
    }
  }
  for (int i = 0; i < stations; ++i) {
    for (int j = 0; j < around; ++j) {
      std::uint32_t a = first + i * (around + 1) + j;
      std::uint32_t b = a + around + 1;
      builder.Quad(a, b, b + 1, a + 1);
    }
  }
  return builder.Finish();
}
}  // namespace

world::VegetationMesh BuildCreatureModel(CreatureModel model) {
  switch (model) {
    case CreatureModel::kSalmonHead:
      return BuildSalmonHead();
    case CreatureModel::kSalmonNeck:
      return BuildSalmonJoint(kSalmonHeadJoint);
    case CreatureModel::kSalmonWaist:
      return BuildSalmonJoint(kSalmonTailJoint);
    case CreatureModel::kSalmonBody:
      return BuildSalmonBody();
    case CreatureModel::kSalmonTail:
      return BuildSalmonTail();
    case CreatureModel::kDroplet: {
      MeshBuilder builder;
      AddEllipsoid(builder, glm::vec3(0.0f), glm::vec3(1.0f), 8, 6,
                   world::kVegetationGlossy, Rgb(215, 232, 245));
      return builder.Finish();
    }
    case CreatureModel::kQuestMarker:
      return BuildQuestMarker(Rgb(255, 196, 36));
    case CreatureModel::kQuestMarkerRepeatable:
      return BuildQuestMarker(Rgb(70, 160, 255));
    case CreatureModel::kSeagullBody:
      return BuildSeagullBody();
    case CreatureModel::kSeagullFoldedWings:
      return BuildSeagullFoldedWings();
    case CreatureModel::kSeagullLeg:
      return BuildSeagullLeg();
    case CreatureModel::kSeagullHead:
      return BuildSeagullHead();
    case CreatureModel::kSeagullBeak:
      return BuildSeagullBeak();
    case CreatureModel::kClod: {
      MeshBuilder builder;
      AddEllipsoid(builder, glm::vec3(0.0f), glm::vec3(1.0f, 0.8f, 0.9f), 6, 5,
                   world::kVegetationPlain, Rgb(92, 68, 48));
      return builder.Finish();
    }
    case CreatureModel::kSeagullWingInnerLeft:
    case CreatureModel::kSeagullWingInnerRight:
      return BuildSeagullWing(
          model == CreatureModel::kSeagullWingInnerLeft ? 1.0f : -1.0f,
          kSeagullWrist.x + 0.015f, 0.17f, 0.9f, -0.02f, 2.0f);
    case CreatureModel::kSeagullWingOuterLeft:
    case CreatureModel::kSeagullWingOuterRight:
      return BuildSeagullWing(
          model == CreatureModel::kSeagullWingOuterLeft ? 1.0f : -1.0f, 0.36f,
          0.155f, 0.3f, 0.11f, 0.5f);
    case CreatureModel::kCount:
      break;
  }
  return world::VegetationMesh();
}

}  // namespace bibo::scene
