#include "TreasureMeshes.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <utility>
#include <vector>

#include "../Util/Math.hpp"
#include "../World/MeshBuilder.hpp"
#include "MeshShapes.hpp"

namespace bibo::scene {

using glm::vec2;
using glm::vec3;
using math::kPi;
using math::kTau;
using world::MeshBuilder;
using world::Rgb;
using world::VegetationMaterial;
using world::VegetationMesh;

namespace {
/**
 * A flat face with sharp edges: its corners are its own
 */
void AddFace(MeshBuilder& builder, std::initializer_list<vec3> corners,
             vec3 normal, vec3 color, VegetationMaterial material,
             float occlusion = 1.0f) {
  std::vector<std::uint32_t> indices;
  for (const vec3& corner : corners) {
    indices.push_back(builder.Add(corner, normal, vec2(0.0f), color, material,
                                  0.0f, 0.0f, occlusion));
  }
  for (std::size_t i = 1; i + 1 < indices.size(); ++i) {
    builder.Triangle(indices[0], indices[i], indices[i + 1]);
  }
}

void AddBox(MeshBuilder& builder, vec3 low, vec3 high, vec3 color,
            VegetationMaterial material) {
  for (int axis = 0; axis < 3; ++axis) {
    const int u = (axis + 1) % 3, v = (axis + 2) % 3;
    for (float side : {-1.0f, 1.0f}) {
      vec3 normal(0.0f), corners[4];
      normal[axis] = side;
      for (int i = 0; i < 4; ++i) {
        corners[i][axis] = side > 0.0f ? high[axis] : low[axis];
        corners[i][u] = i == 1 || i == 2 ? high[u] : low[u];
        corners[i][v] = i >= 2 ? high[v] : low[v];
      }
      AddFace(builder, {corners[0], corners[1], corners[2], corners[3]}, normal,
              color, material, side < 0.0f && axis == 1 ? 0.6f : 1.0f);
    }
  }
}

/**
 * Something round along an axis: rings between the points of its outline
 * @param position Where a point of the ring is, from the point of the outline
 * and the direction around the axis (x: cosine, y: sine)
 */
template <typename Position, typename Color>
void AddRings(MeshBuilder& builder, int rings, int sides,
              VegetationMaterial material, Position position, Color color) {
  const std::size_t first_vertex = builder.mesh.vertices.size();
  const std::size_t first_index = builder.mesh.indices.size();
  for (int i = 0; i <= rings; ++i) {
    const float along = static_cast<float>(i) / static_cast<float>(rings);
    for (int j = 0; j < sides; ++j) {
      const float angle =
          kTau * static_cast<float>(j) / static_cast<float>(sides);
      const vec2 around(std::cos(angle), std::sin(angle));
      builder.Add(position(along, around), math::kUp, vec2(0.0f),
                  color(along, around), material, 0.0f, 0.0f,
                  glm::mix(0.7f, 1.0f, 0.5f + 0.5f * around.y));
    }
  }
  const std::uint32_t first = static_cast<std::uint32_t>(first_vertex);
  for (int i = 0; i < rings; ++i) {
    for (int j = 0; j < sides; ++j) {
      const std::uint32_t a = first + static_cast<std::uint32_t>(i * sides + j);
      const std::uint32_t b =
          first + static_cast<std::uint32_t>(i * sides + (j + 1) % sides);
      const std::uint32_t up = static_cast<std::uint32_t>(sides);
      builder.mesh.indices.insert(builder.mesh.indices.end(),
                                  {a, b, b + up, a, b + up, a + up});
    }
  }
  // The triangles face outwards, whichever way the rings go
  std::vector<std::uint32_t>& indices = builder.mesh.indices;
  const vec3 inside =
      0.5f * (builder.mesh.vertices[first_vertex].position +
              builder.mesh.vertices[first_vertex + sides / 2].position);
  float volume = 0.0f;
  for (std::size_t i = first_index; i < indices.size(); i += 3) {
    const vec3 a = builder.mesh.vertices[indices[i]].position - inside,
               b = builder.mesh.vertices[indices[i + 1]].position - inside,
               c = builder.mesh.vertices[indices[i + 2]].position - inside;
    volume += dot(a, cross(b, c));
  }
  if (volume < 0.0f) {
    for (std::size_t i = first_index; i < indices.size(); i += 3) {
      std::swap(indices[i + 1], indices[i + 2]);
    }
  }
  builder.SmoothNormals(first_vertex, first_index);
}

/**
 * A flat fin that is seen from both sides
 */
void AddFlatFin(MeshBuilder& builder, std::initializer_list<vec3> outline,
                vec3 color) {
  const std::vector<vec3> points(outline);
  const vec3 normal =
      normalize(cross(points[1] - points[0], points[2] - points[0]));
  AddFace(builder, outline, normal, color, world::kVegetationGlossy);
}

/**
 * A piece of honeycomb: a cell in the middle of six, the wax around them and
 * the honey in them, which glows a little
 */
VegetationMesh BuildHoneycomb() {
  MeshBuilder builder;
  const vec3 wax = Rgb(255, 186, 44), edge = Rgb(214, 132, 22),
             honey = Rgb(196, 112, 16);
  const float outer = 0.36f, inner = 0.275f, half = 0.17f, fill = 0.1f;
  for (int cell = 0; cell < 7; ++cell) {
    vec3 middle(0.0f);
    if (cell > 0) {
      const float turn = kPi / 3.0f * static_cast<float>(cell);
      middle = std::sqrt(3.0f) * outer * 0.985f *
               vec3(std::cos(turn), std::sin(turn), 0.0f);
    }
    for (int i = 0; i < 6; ++i) {
      const float from = kPi / 3.0f * (static_cast<float>(i) + 0.5f);
      const float to = from + kPi / 3.0f;
      const vec3 a(std::cos(from), std::sin(from), 0.0f),
          b(std::cos(to), std::sin(to), 0.0f);
      const vec3 out = normalize(a + b);
      const vec3 depth(0.0f, 0.0f, half);
      AddFace(builder,
              {middle + a * outer - depth, middle + b * outer - depth,
               middle + b * outer + depth, middle + a * outer + depth},
              out, edge, world::kVegetationGlossy);
      for (float side : {1.0f, -1.0f}) {
        const vec3 front = side * depth, sunk(0.0f, 0.0f, side * fill);
        const vec3 normal(0.0f, 0.0f, side);
        AddFace(builder,
                {middle + a * outer + front, middle + b * outer + front,
                 middle + b * inner + front, middle + a * inner + front},
                normal, wax, world::kVegetationGlossy);
        AddFace(builder,
                {middle + a * inner + front, middle + b * inner + front,
                 middle + b * inner + sunk, middle + a * inner + sunk},
                -out, edge, world::kVegetationGlossy, 0.7f);
        AddFace(builder,
                {middle + sunk, middle + a * inner + sunk,
                 middle + b * inner + sunk},
                normal, honey, world::kVegetationGlow);
      }
    }
  }
  return builder.Finish();
}

/**
 * A star with five points that is thick in the middle
 */
VegetationMesh BuildStar() {
  MeshBuilder builder;
  const vec3 light = Rgb(255, 214, 90), dark = Rgb(236, 168, 40);
  for (int i = 0; i < 10; ++i) {
    vec3 corners[2];
    for (int k = 0; k < 2; ++k) {
      const float angle = kPi / 2.0f + kPi / 5.0f * static_cast<float>(i + k);
      corners[k] = ((i + k) % 2 == 0 ? 1.0f : 0.46f) *
                   vec3(std::cos(angle), std::sin(angle), 0.0f);
    }
    for (float side : {1.0f, -1.0f}) {
      const vec3 middle(0.0f, 0.0f, 0.3f * side);
      vec3 normal = normalize(cross(corners[0] - middle, corners[1] - middle));
      normal *= normal.z * side < 0.0f ? -1.0f : 1.0f;
      AddFace(builder, {middle, corners[0], corners[1]}, normal,
              i % 2 == 0 ? light : dark, world::kVegetationGlow);
    }
  }
  return builder.Finish();
}

VegetationMesh BuildBottle() {
  MeshBuilder builder;
  const vec3 glass = Rgb(58, 142, 116), paper = Rgb(246, 232, 196);
  // Radius from the bottom to the mouth
  auto radius = [](float along) {
    const float body = 0.33f * std::sqrt(math::Smooth(along / 0.06f));
    return glm::mix(body, 0.12f, math::Smooth((along - 0.55f) / 0.22f)) *
           (along > 0.999f ? 0.0f : 1.0f);
  };
  AddRings(
      builder, 40, 20, world::kVegetationGlossy,
      [&](float along, vec2 around) {
        const float r = radius(along);
        return vec3(around.x * r, -1.0f + 1.78f * along, -around.y * r);
      },
      [&](float along, vec2) {
        // The letter shows through the glass
        return along > 0.14f && along < 0.5f ? glm::mix(glass, paper, 0.8f)
                                             : glass;
      });
  AddEllipsoid(builder, vec3(0.0f, 0.74f, 0.0f), vec3(0.15f, 0.05f, 0.15f), 14,
               6, world::kVegetationGlossy, glass);
  AddEllipsoid(builder, vec3(0.0f, 0.86f, 0.0f), vec3(0.11f, 0.13f, 0.11f), 12,
               8, world::kVegetationPlain, Rgb(176, 124, 72));
  // A red ribbon around the letter
  AddRings(
      builder, 2, 20, world::kVegetationPlain,
      [](float along, vec2 around) {
        return vec3(around.x * 0.342f, -0.46f + 0.09f * along,
                    -around.y * 0.342f);
      },
      [](float, vec2) { return Rgb(206, 54, 44); });
  return builder.Finish();
}

const vec3 kChestWood = Rgb(126, 78, 42), kChestGold = Rgb(240, 180, 60);
const float kChestHalfWidth = 0.58f, kChestHalfDepth = 0.36f;

VegetationMesh BuildChest() {
  MeshBuilder builder;
  const float w = kChestHalfWidth, d = kChestHalfDepth, h = kChestHinge.y;
  const float wall = 0.05f;
  const VegetationMaterial plain = world::kVegetationPlain;
  AddBox(builder, vec3(-w, 0.0f, -d), vec3(w, 0.06f, d), kChestWood, plain);
  AddBox(builder, vec3(-w, 0.06f, d - wall), vec3(w, h, d), kChestWood, plain);
  AddBox(builder, vec3(-w, 0.06f, -d), vec3(w, h, -d + wall), kChestWood,
         plain);
  AddBox(builder, vec3(-w, 0.06f, -d + wall), vec3(-w + wall, h, d - wall),
         kChestWood, plain);
  AddBox(builder, vec3(w - wall, 0.06f, -d + wall), vec3(w, h, d - wall),
         kChestWood, plain);
  // Metal at the corners and the lock
  for (float side : {-1.0f, 1.0f}) {
    const float x = side * (w - 0.06f);
    AddBox(builder, vec3(x - 0.075f, 0.0f, -d - 0.015f),
           vec3(x + 0.075f, h - 0.005f, d + 0.015f), kChestGold,
           world::kVegetationGlossy);
  }
  AddBox(builder, vec3(-0.09f, h - 0.2f, d - 0.01f),
         vec3(0.09f, h - 0.02f, d + 0.045f), kChestGold,
         world::kVegetationGlossy);
  // The gold in it, seen when the lid is open
  AddEllipsoid(builder, vec3(0.0f, 0.27f, 0.0f),
               vec3(w - 0.14f, 0.16f, d - wall), 20, 8, world::kVegetationGlow,
               [](vec3 direction) {
                 const float coin = std::sin(direction.x * 23.0f) *
                                    std::sin(direction.z * 19.0f);
                 return glm::mix(Rgb(166, 104, 14), Rgb(222, 158, 34),
                                 0.5f + 0.5f * coin);
               });
  return builder.Finish();
}

/**
 * Half of a barrel, closed when it is not turned
 */
VegetationMesh BuildChestLid() {
  MeshBuilder builder;
  const float d = 2.0f * kChestHalfDepth, height = 0.27f;
  const int steps = 10;
  auto arch = [&](float along, float size) {
    const float angle = kPi * along;
    return vec2(0.5f * d * (1.0f - std::cos(angle) * size),
                height * std::sin(angle) * size);
  };
  auto strip = [&](float from, float to, float size, vec3 color,
                   VegetationMaterial material) {
    for (int i = 0; i < steps; ++i) {
      const vec2 a = arch(static_cast<float>(i) / steps, size),
                 b = arch(static_cast<float>(i + 1) / steps, size);
      const vec2 along = normalize(b - a);
      AddFace(builder,
              {vec3(from, a.y, a.x), vec3(to, a.y, a.x), vec3(to, b.y, b.x),
               vec3(from, b.y, b.x)},
              vec3(0.0f, along.x, -along.y), color, material);
      for (float x : {from, to}) {
        AddFace(builder,
                {vec3(x, 0.0f, 0.5f * d), vec3(x, a.y, a.x), vec3(x, b.y, b.x)},
                vec3(x == from ? -1.0f : 1.0f, 0.0f, 0.0f), color, material);
      }
    }
    // Underneath
    AddFace(builder,
            {vec3(from, 0.0f, 0.0f), vec3(to, 0.0f, 0.0f), vec3(to, 0.0f, d),
             vec3(from, 0.0f, d)},
            vec3(0.0f, -1.0f, 0.0f), color, material, 0.5f);
  };
  strip(-kChestHalfWidth, kChestHalfWidth, 1.0f, kChestWood,
        world::kVegetationPlain);
  for (float side : {-1.0f, 1.0f}) {
    const float x = side * (kChestHalfWidth - 0.06f);
    strip(x - 0.075f, x + 0.075f, 1.05f, kChestGold, world::kVegetationGlossy);
  }
  return builder.Finish();
}

/**
 * How high the ice is at a place of the floe
 * @param away Part of the way from the middle to its edge
 */
float FloeHeight(float away, vec2 around) {
  // Level on top with a shore all around that a swimming bear can walk up
  const float top = 0.13f, edge = -0.11f;
  float height =
      glm::mix(top, edge, std::clamp((away - 0.68f) / 0.32f, 0.0f, 1.0f));
  // A hummock at one side, where the ice was pushed together
  const vec2 at = away * around;
  height +=
      0.26f * math::Smooth(1.0f - distance(at, vec2(-0.42f, 0.36f)) / 0.26f);
  height +=
      0.13f * math::Smooth(1.0f - distance(at, vec2(-0.16f, 0.56f)) / 0.2f);
  return height;
}

VegetationMesh BuildIceFloe() {
  MeshBuilder builder;
  const vec3 snow = Rgb(240, 246, 252), ice = Rgb(150, 208, 232),
             deep = Rgb(70, 146, 186);
  const int sides = 40, rings = 18;
  auto outline = [](vec2 around) {
    const float angle = std::atan2(around.y, around.x);
    return 0.955f + 0.022f * std::sin(3.0f * angle + 0.7f) +
           0.014f * std::sin(7.0f * angle);
  };
  AddRings(
      builder, rings + 5, sides, world::kVegetationPlain,
      [&](float along, vec2 around) {
        const float ring = along * static_cast<float>(rings + 5);
        const float size = outline(around);
        if (ring < static_cast<float>(rings) + 0.5f) {
          const float away = ring / static_cast<float>(rings);
          return vec3(around.x * away * size, FloeHeight(away, around),
                      around.y * away * size);
        }
        // Under water
        const float down = (ring - static_cast<float>(rings)) / 5.0f;
        const float away = size * std::sqrt(std::max(1.0f - down * down, 0.0f));
        return vec3(around.x * away, -0.11f - 0.2f * down, around.y * away);
      },
      [&](float along, vec2 around) {
        const float ring = along * static_cast<float>(rings + 5);
        const float away = ring / static_cast<float>(rings);
        if (away > 1.01f) {
          return deep;
        }
        // Snow on top, bare ice at the shore
        const float height = FloeHeight(away, around);
        return glm::mix(ice, snow, math::Smooth((height - 0.0f) / 0.11f));
      });
  return builder.Finish();
}

/**
 * Half the height and the width of an animal of the sea along its length
 */
struct SeaShape {
  float (*radius)(float z);  // z: -1 at the flukes to 1 at the snout
  float width, height;       // times the radius
  float lift;                // of its middle towards the tail
};

/**
 * Smooth between the radii at some places along the length
 */
float Outline(std::span<const vec2> points, float z) {
  for (std::size_t i = 1; i < points.size(); ++i) {
    if (z <= points[i].x) {
      const float t = (z - points[i - 1].x) / (points[i].x - points[i - 1].x);
      return glm::mix(points[i - 1].y, points[i].y, math::Smooth(t));
    }
  }
  return points.back().y;
}

float DolphinRadius(float z) {
  // The thin end of the tail, the body, the forehead, the beak
  const vec2 points[] = {{-0.93f, 0.025f}, {-0.7f, 0.05f},  {-0.35f, 0.115f},
                         {0.0f, 0.168f},   {0.25f, 0.178f}, {0.5f, 0.155f},
                         {0.66f, 0.12f},   {0.76f, 0.055f}, {0.94f, 0.04f},
                         {1.0f, 0.004f}};
  return Outline(points, z);
}

float WhaleRadius(float z) {
  const float head =
      z > 0.35f ? std::sqrt(std::max(
                      0.0f, 1.0f - std::pow((z - 0.35f) / 0.65f, 2.6f)))
                : 1.0f;
  const float tail = z < 0.2f ? math::Smooth((z + 1.25f) / 1.45f) : 1.0f;
  return std::max(0.27f * head * tail, z < 0.0f ? 0.045f : 0.0f);
}

/**
 * The body between two places along its length
 * @param origin Of the part, along the length
 */
template <typename Color>
void AddSeaBody(MeshBuilder& builder, const SeaShape& shape, float from,
                float to, float origin, Color color) {
  AddRings(
      builder, 36, 24, world::kVegetationGlossy,
      [&](float along, vec2 around) {
        const float z = glm::mix(from, to, along);
        const float r = shape.radius(z);
        const float lift = shape.lift * std::max(-z, 0.0f);
        return vec3(around.x * r * shape.width,
                    around.y * r * shape.height + lift, z - origin);
      },
      [&](float along, vec2 around) {
        return color(glm::mix(from, to, along), around);
      });
}

void AddFlukes(MeshBuilder& builder, float z, float y, float span, float chord,
               vec3 color) {
  for (float side : {1.0f, -1.0f}) {
    AddFlatFin(builder,
               {vec3(0.0f, y, z + chord),
                vec3(0.45f * side * span, y, z + 0.55f * chord),
                vec3(side * span, y, z - 0.35f * chord),
                vec3(0.4f * side * span, y, z - 0.12f * chord),
                vec3(0.0f, y, z + 0.1f * chord)},
               color);
  }
}

vec3 DolphinColor(float z, vec2 around) {
  const vec3 back = Rgb(52, 74, 100), side = Rgb(104, 134, 160),
             belly = Rgb(236, 240, 242);
  const float height = around.y + 0.12f * std::sin(5.0f * z);
  return glm::mix(glm::mix(belly, side, glm::smoothstep(-0.65f, -0.4f, height)),
                  back, glm::smoothstep(-0.05f, 0.25f, height));
}

VegetationMesh BuildDolphin(bool tail) {
  MeshBuilder builder;
  const SeaShape shape{DolphinRadius, 0.92f, 1.05f, 0.03f};
  const vec3 fin = Rgb(66, 90, 116);
  if (tail) {
    AddSeaBody(builder, shape, -0.93f, kDolphinTailJoint + 0.02f,
               kDolphinTailJoint, DolphinColor);
    AddFlukes(builder, -0.93f - kDolphinTailJoint, 0.026f, 0.27f, 0.17f, fin);
    return builder.Finish();
  }
  AddSeaBody(builder, shape, kDolphinTailJoint - 0.02f, 1.0f, 0.0f,
             DolphinColor);
  const float back = 1.05f * DolphinRadius(0.0f);
  AddFlatFin(builder,
             {vec3(0.0f, back - 0.02f, 0.16f), vec3(0.0f, back + 0.12f, 0.03f),
              vec3(0.0f, back + 0.19f, -0.1f), vec3(0.0f, back + 0.08f, -0.06f),
              vec3(0.0f, back - 0.03f, -0.07f)},
             fin);
  for (float side : {1.0f, -1.0f}) {
    AddFlatFin(
        builder,
        {vec3(side * 0.12f, -0.08f, 0.48f), vec3(side * 0.25f, -0.17f, 0.33f),
         vec3(side * 0.31f, -0.24f, 0.17f), vec3(side * 0.13f, -0.1f, 0.3f)},
        fin);
    AddEllipsoid(builder, vec3(side * 0.112f, 0.012f, 0.64f), vec3(0.018f), 8,
                 6, world::kVegetationGlossy, Rgb(16, 18, 24));
  }
  return builder.Finish();
}

vec3 WhaleColor(float z, vec2 around) {
  const vec3 back = Rgb(52, 74, 98), belly = Rgb(196, 208, 214);
  // The grooves of its throat
  const float groove =
      z > 0.0f && std::sin(std::atan2(around.x, -around.y) * 22.0f) > 0.3f
          ? 0.75f
          : 1.0f;
  return glm::mix(belly * groove, back,
                  glm::smoothstep(-0.35f, -0.05f, around.y));
}

VegetationMesh BuildWhale(bool tail) {
  MeshBuilder builder;
  const SeaShape shape{WhaleRadius, 1.0f, 0.86f, 0.06f};
  const vec3 fin = Rgb(44, 62, 84);
  if (tail) {
    AddSeaBody(builder, shape, -0.92f, kWhaleTailJoint + 0.03f, kWhaleTailJoint,
               WhaleColor);
    AddFlukes(builder, -0.92f - kWhaleTailJoint, 0.055f, 0.36f, 0.24f, fin);
    return builder.Finish();
  }
  AddSeaBody(builder, shape, kWhaleTailJoint - 0.03f, 1.0f, 0.0f, WhaleColor);
  AddEllipsoid(builder, vec3(0.0f, 0.215f, 0.62f), vec3(0.035f, 0.02f, 0.05f),
               10, 6, world::kVegetationGlossy, Rgb(34, 48, 66));
  const float back = 0.86f * WhaleRadius(-0.2f);
  AddFlatFin(builder,
             {vec3(0.0f, back - 0.01f, -0.1f), vec3(0.0f, back + 0.07f, -0.24f),
              vec3(0.0f, back - 0.02f, -0.27f)},
             fin);
  for (float side : {1.0f, -1.0f}) {
    AddFlatFin(
        builder,
        {vec3(side * 0.22f, -0.08f, 0.42f), vec3(side * 0.46f, -0.17f, 0.26f),
         vec3(side * 0.56f, -0.22f, 0.08f), vec3(side * 0.22f, -0.1f, 0.24f)},
        fin);
    AddEllipsoid(builder, vec3(side * 0.225f, -0.03f, 0.68f), vec3(0.018f), 8,
                 6, world::kVegetationGlossy, Rgb(12, 14, 18));
  }
  return builder.Finish();
}

VegetationMesh BuildButterflyWing(vec3 color) {
  MeshBuilder builder;
  const vec3 edge = Rgb(38, 26, 24);
  auto wing = [&](std::initializer_list<vec2> outline, float size, float y,
                  vec3 shade) {
    std::vector<std::uint32_t> indices;
    for (const vec2& point : outline) {
      indices.push_back(builder.Add(
          size * vec3(point.x, 0.0f, point.y) + math::kUp * y, math::kUp,
          vec2(0.0f), shade, world::kVegetationPlain, 0.0f, 0.0f, 1.0f));
    }
    for (std::size_t i = 1; i + 1 < indices.size(); ++i) {
      builder.Triangle(indices[0], indices[i], indices[i + 1]);
    }
  };
  // The front and the back wing, the color on both sides of the dark edge
  for (float y : {-0.004f, 0.0f, 0.004f}) {
    const float size = y == 0.0f ? 1.0f : 0.8f;
    const vec3 shade = y == 0.0f ? edge : color;
    wing({{0.0f, 0.02f},
          {0.45f, 0.6f},
          {0.8f, 0.58f},
          {0.78f, 0.25f},
          {0.5f, 0.0f}},
         size, y, shade);
    wing({{0.0f, 0.0f},
          {0.5f, 0.02f},
          {0.62f, -0.25f},
          {0.45f, -0.52f},
          {0.18f, -0.45f}},
         size, y, y == 0.0f ? edge : 0.85f * color);
  }
  return builder.Finish();
}
}  // namespace

VegetationMesh BuildTreasureModel(CreatureModel model) {
  switch (model) {
    case CreatureModel::kHoneycomb:
      return BuildHoneycomb();
    case CreatureModel::kStar:
      return BuildStar();
    case CreatureModel::kBottle:
      return BuildBottle();
    case CreatureModel::kChest:
      return BuildChest();
    case CreatureModel::kChestLid:
      return BuildChestLid();
    case CreatureModel::kIceFloe:
      return BuildIceFloe();
    case CreatureModel::kDolphin:
    case CreatureModel::kDolphinTail:
      return BuildDolphin(model == CreatureModel::kDolphinTail);
    case CreatureModel::kWhale:
    case CreatureModel::kWhaleTail:
      return BuildWhale(model == CreatureModel::kWhaleTail);
    case CreatureModel::kButterflyWingOrange:
      return BuildButterflyWing(Rgb(244, 138, 32));
    case CreatureModel::kButterflyWingBlue:
      return BuildButterflyWing(Rgb(92, 158, 244));
    default:
      return VegetationMesh();
  }
}

}  // namespace bibo::scene
