#include "FurryModel.hpp"

#include <algorithm>
#include <cmath>

namespace bibo::scene {

using resources::SkinnedModel;

namespace {
/**
 * A smooth curve through the rings (Catmull-Rom spline)
 */
FurryModelBuilder::Ring RingAt(
    const std::vector<FurryModelBuilder::Ring>& rings, float t) {
  using Ring = FurryModelBuilder::Ring;
  const int last = static_cast<int>(rings.size()) - 1;
  t = std::clamp(t, 0.0f, static_cast<float>(last));
  int i = std::min(static_cast<int>(t), last - 1);
  float u = t - static_cast<float>(i);
  const Ring &a = rings[std::max(i - 1, 0)], &b = rings[i], &c = rings[i + 1],
             &d = rings[std::min(i + 2, last)];
  auto spline = [u](auto p0, auto p1, auto p2, auto p3) {
    return 0.5f * (2.0f * p1 + (p2 - p0) * u +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * (u * u) +
                   (3.0f * p1 - p0 - 3.0f * p2 + p3) * (u * u * u));
  };
  return {spline(a.center, b.center, c.center, d.center),
          std::max(spline(a.side, b.side, c.side, d.side), 1e-4f),
          std::max(spline(a.outer, b.outer, c.outer, d.outer), 1e-4f),
          std::max(spline(a.inner, b.inner, c.inner, d.inner), 1e-4f)};
}
}  // namespace

std::vector<glm::vec3> FurryModel::RestPositions() const {
  std::vector<glm::vec3> rest = positions;
  if (!joints.empty()) {
    for (std::size_t v = 0; v < rest.size(); ++v) {
      rest[v] += joints[parts[v]];
    }
  }
  return rest;
}

FurryModel::Placement FurryModel::Place(
    std::size_t vertex, const std::vector<glm::mat4>& pose) const {
  std::size_t part = static_cast<std::size_t>(parts[vertex]);
  const glm::mat4& own = pose[part < pose.size() ? part : 0];
  glm::vec3 local = positions[vertex];
  Placement placement{glm::vec3(own * glm::vec4(local, 1.0f)), glm::mat3(own)};
  float weight = blend_weights[vertex];
  std::size_t second = static_cast<std::size_t>(blend_parts[vertex]);
  if (weight > 0.0f && second < pose.size()) {
    // The same point of the model at rest in the space of the second part
    const glm::mat4& other = pose[second];
    local += joints[part] - joints[second];
    placement.position = glm::mix(
        placement.position, glm::vec3(other * glm::vec4(local, 1.0f)), weight);
    placement.rotation =
        placement.rotation * (1.0f - weight) + glm::mat3(other) * weight;
  }
  return placement;
}

unsigned int FurryModelBuilder::Add(glm::vec3 position, glm::vec3 normal,
                                    glm::vec4 color,
                                    SkinnedModel::Surface surface, int part,
                                    bool spine, glm::vec3 comb) {
  model_.positions.push_back(position);
  model_.normals.push_back(glm::length(normal) > 1e-6f
                               ? glm::normalize(normal)
                               : glm::vec3(0.0f, 1.0f, 0.0f));
  model_.colors.push_back(color);
  model_.surfaces.push_back(static_cast<float>(surface));
  model_.parts.push_back(part);
  model_.blend_parts.push_back(part);
  model_.blend_weights.push_back(0.0f);
  model_.combs.push_back(glm::length(comb) > 1e-6f
                             ? glm::normalize(comb)
                             : glm::vec3(0.0f, 0.0f, -1.0f));
  model_.spines.push_back(spine);
  return static_cast<unsigned int>(model_.positions.size() - 1);
}

void FurryModelBuilder::Loft(
    const std::vector<Ring>& rings, const std::vector<Bone>& bones, int around,
    int steps, const std::function<LoftLook(const LoftPoint&)>& look) {
  const float pi = glm::pi<float>();
  const int cap_steps = 3;
  const float last = static_cast<float>(rings.size() - 1);
  const glm::vec3 side(1.0f, 0.0f, 0.0f);
  auto along_at = [&](float t) {
    return glm::normalize(RingAt(rings, std::min(t + 0.05f, last)).center -
                          RingAt(rings, std::max(t - 0.05f, 0.0f)).center);
  };

  // The rows of vertices: the first cap, the rings, the second cap. A cap is
  // half an ellipsoid as deep as its ring is thick.
  struct Row {
    float t;
    float size;    // of the ring: shrinks towards the ends of the caps
    float beyond;  // how far it is moved out along the middle line
  };
  std::vector<Row> rows;
  auto cap = [&](float t, float sign, int k) {
    Ring ring = RingAt(rings, t);
    float depth = 0.33f * (ring.side + ring.outer + ring.inner);
    float angle =
        0.5f * pi * static_cast<float>(k) / static_cast<float>(cap_steps);
    rows.push_back({t, std::cos(angle), sign * depth * std::sin(angle)});
  };
  for (int k = cap_steps; k > 0; --k) {
    cap(0.0f, -1.0f, k);
  }
  const int middle = static_cast<int>(rings.size() - 1) * steps;
  for (int i = 0; i <= middle; ++i) {
    rows.push_back(
        {static_cast<float>(i) / static_cast<float>(steps), 1.0f, 0.0f});
  }
  for (int k = 1; k <= cap_steps; ++k) {
    cap(last, 1.0f, k);
  }

  std::vector<LoftPoint> points;
  std::vector<glm::vec3> normals;
  for (const Row& row : rows) {
    Ring ring = RingAt(rings, row.t);
    glm::vec3 along = along_at(row.t);
    glm::vec3 out = glm::normalize(glm::cross(along, side));
    for (int j = 0; j < around; ++j) {
      float angle =
          2.0f * pi * static_cast<float>(j) / static_cast<float>(around);
      glm::vec2 direction(std::sin(angle), std::cos(angle));
      float height = direction.y > 0.0f ? ring.outer : ring.inner;
      points.push_back({row.t,
                        ring.center + along * row.beyond +
                            row.size * (side * (direction.x * ring.side) +
                                        out * (direction.y * height)),
                        along, direction});
      normals.push_back(glm::vec3(0.0f));
    }
  }

  // Two triangles between every two neighbors of two rows, facing outwards
  std::vector<unsigned int> triangles;
  auto add_triangle = [&](unsigned int a, unsigned int b, unsigned int c) {
    glm::vec3 face = glm::cross(points[b].position - points[a].position,
                                points[c].position - points[a].position);
    if (glm::length(face) < 1e-12f) {
      return;  // at the end of a cap, where the ring is a point
    }
    triangles.insert(triangles.end(), {a, b, c});
    for (unsigned int v : {a, b, c}) {
      normals[v] += face;
    }
  };
  for (int i = 0; i + 1 < static_cast<int>(rows.size()); ++i) {
    for (int j = 0; j < around; ++j) {
      unsigned int a = static_cast<unsigned int>(i * around + j);
      unsigned int b = static_cast<unsigned int>(i * around + (j + 1) % around);
      unsigned int c = a + static_cast<unsigned int>(around);
      unsigned int d = b + static_cast<unsigned int>(around);
      add_triangle(a, c, b);
      add_triangle(b, c, d);
    }
  }

  const unsigned int first = static_cast<unsigned int>(model_.positions.size());
  for (std::size_t v = 0; v < points.size(); ++v) {
    const LoftPoint& point = points[v];
    const Row& row = rows[v / static_cast<std::size_t>(around)];
    // (the vertices at the end of a cap are all in one place)
    glm::vec3 normal = row.size > 0.01f && glm::length(normals[v]) > 1e-12f
                           ? glm::normalize(normals[v])
                           : (row.beyond < 0.0f ? -point.along : point.along);
    // The bone it is on, and the one of the closest joint
    std::size_t bone = 0;
    while (bone + 1 < bones.size() && point.t >= bones[bone + 1].start) {
      ++bone;
    }
    int part = bones[bone].part, second = part;
    float weight = 0.0f;
    auto follow = [&](const Bone& other, float joint, float width) {
      // Half at the joint, nothing at the end of the transition
      float share = 0.5f * (1.0f - glm::smoothstep(0.0f, width,
                                                   std::abs(point.t - joint)));
      if (share > weight) {
        weight = share;
        second = other.part;
      }
    };
    if (bone > 0) {
      follow(bones[bone - 1], bones[bone].start, bones[bone].blend);
    }
    if (bone + 1 < bones.size()) {
      follow(bones[bone + 1], bones[bone + 1].start, bones[bone + 1].blend);
    }
    LoftLook appearance = look(point);
    Add(point.position - model_.joints[part], normal, appearance.color,
        SkinnedModel::kFur, part, false,
        CombAlong(normal, appearance.comb) + normal * appearance.fluff);
    model_.blend_parts.back() = second;
    model_.blend_weights.back() = weight;
  }
  std::size_t first_triangle = TriangleCount();
  for (unsigned int index : triangles) {
    model_.indices.push_back(first + index);
  }
  GrowFur(first_triangle, TriangleCount());
}

std::size_t FurryModelBuilder::Ellipsoid(glm::vec3 center, glm::vec3 radii,
                                         int longitude, int latitude,
                                         glm::vec4 color,
                                         SkinnedModel::Surface surface,
                                         int part) {
  return Sphere(longitude, latitude, [&](glm::vec3 direction) {
    return Add(center + direction * radii, direction / radii, color, surface,
               part);
  });
}

glm::vec3 FurryModelBuilder::CombAlong(glm::vec3 normal, glm::vec3 wanted) {
  glm::vec3 tangent = wanted - normal * glm::dot(wanted, normal);
  return glm::length(tangent) > 1e-4f
             ? glm::normalize(tangent)
             : glm::normalize(glm::cross(normal, glm::vec3(1.0f, 0.0f, 0.0f)) +
                              glm::vec3(0.0f, -1e-3f, 0.0f));
}

void FurryModelBuilder::Eye(glm::vec3 center, glm::vec3 gaze, float radius,
                            int part) {
  glm::vec3 x = glm::normalize(glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), gaze));
  glm::vec3 y = glm::cross(gaze, x);
  Sphere(14, 10, [&](glm::vec3 d) {
    glm::vec4 color(
        glm::vec3(glm::dot(d, x), glm::dot(d, y), glm::dot(d, gaze)) * 0.5f +
            0.5f,
        0.0f);
    return Add(center + d * radius, d, color, SkinnedModel::kEye, part);
  });
}

void FurryModelBuilder::FurryEllipsoid(glm::vec3 center, glm::vec3 radii,
                                       glm::vec3 color, float fur_length,
                                       glm::vec3 comb, int part) {
  std::size_t first = Sphere(14, 10, [&](glm::vec3 d) {
    glm::vec3 normal = glm::normalize(d / radii);
    return Add(center + d * radii, normal, glm::vec4(color, fur_length),
               SkinnedModel::kFur, part, false, CombAlong(normal, comb));
  });
  GrowFur(first, TriangleCount());
}

void FurryModelBuilder::AddDigits(const Digits& digits, int part) {
  // A spindle along a direction
  auto spindle = [&](glm::vec3 center, glm::vec3 direction, glm::vec3 radii,
                     glm::vec3 color, SkinnedModel::Surface surface,
                     int longitude, int latitude) {
    glm::vec3 x =
        glm::normalize(glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), direction));
    glm::mat3 axes(x, glm::cross(direction, x), direction);
    Sphere(longitude, latitude, [&](glm::vec3 d) {
      return Add(center + axes * (d * radii), axes * glm::normalize(d / radii),
                 glm::vec4(color, 0.0f), surface, part);
    });
  };
  for (int digit = 0; digit < digits.count; ++digit) {
    float t = digits.count > 1 ? static_cast<float>(digit) /
                                         static_cast<float>(digits.count - 1) -
                                     0.5f
                               : 0.0f;
    float angle = digits.spread * t;
    // The outer ones are shorter
    float length = digits.length * (1.0f - 0.9f * t * t);
    glm::vec3 direction =
        glm::normalize(glm::vec3(std::sin(angle), -0.12f, std::cos(angle)));
    glm::vec3 base = digits.base + glm::vec3(digits.width * t, 0.0f, 0.0f);
    float thickness = digits.thickness;
    spindle(base + direction * (0.5f * length), direction,
            glm::vec3(thickness, 0.85f * thickness, 0.5f * length + thickness),
            digits.color, SkinnedModel::kFur, 8, 6);
    glm::vec3 down(0.0f, -0.25f, 0.0f);
    spindle(base + direction * (length + 0.4f * digits.claw),
            glm::normalize(direction + down),
            glm::vec3(0.45f * thickness, 0.45f * thickness, 0.6f * digits.claw),
            digits.claw_color, SkinnedModel::kClaw, 6, 4);
  }
}

void FurryModelBuilder::Triangle(unsigned int a, unsigned int b,
                                 unsigned int c) {
  const std::vector<glm::vec3>& p = model_.positions;
  glm::vec3 face = glm::cross(p[b] - p[a], p[c] - p[a]);
  if (glm::dot(face, model_.normals[a] + model_.normals[b] +
                         model_.normals[c]) < 0.0f) {
    std::swap(b, c);
  }
  model_.indices.insert(model_.indices.end(), {a, b, c});
}

void FurryModelBuilder::SmoothNormals(std::size_t first_triangle,
                                      std::size_t last_triangle) {
  std::vector<glm::vec3> sums(model_.positions.size(), glm::vec3(0.0f));
  std::vector<bool> used(model_.positions.size(), false);
  for (std::size_t t = first_triangle; t < last_triangle; ++t) {
    unsigned int a = model_.indices[t * 3], b = model_.indices[t * 3 + 1],
                 c = model_.indices[t * 3 + 2];
    glm::vec3 face = glm::cross(model_.positions[b] - model_.positions[a],
                                model_.positions[c] - model_.positions[a]);
    for (unsigned int v : {a, b, c}) {
      sums[v] += face;
      used[v] = true;
    }
  }
  for (std::size_t v = 0; v < sums.size(); ++v) {
    if (used[v] && glm::length(sums[v]) > 1e-12f) {
      model_.normals[v] = glm::normalize(sums[v]);
    }
  }
}

void FurryModelBuilder::GrowFur(std::size_t first_triangle,
                                std::size_t last_triangle) {
  model_.fur_triangles.insert(model_.fur_triangles.end(),
                              model_.indices.begin() + first_triangle * 3,
                              model_.indices.begin() + last_triangle * 3);
}

void FurryModelBuilder::CombFur(std::size_t first_triangle,
                                std::size_t last_triangle, glm::vec3 wanted) {
  for (std::size_t i = first_triangle * 3; i < last_triangle * 3; ++i) {
    unsigned int v = model_.indices[i];
    model_.combs[v] = CombAlong(model_.normals[v], wanted);
  }
}

void FurryModelBuilder::GrowFurAndSpines(std::size_t first_triangle,
                                         std::size_t last_triangle) {
  for (std::size_t t = first_triangle; t < last_triangle; ++t) {
    int spine_vertices = 0;
    for (int k = 0; k < 3; ++k) {
      spine_vertices += model_.spines[model_.indices[t * 3 + k]] ? 1 : 0;
    }
    std::vector<unsigned int>& target =
        spine_vertices >= 2 ? model_.spine_triangles : model_.fur_triangles;
    target.insert(target.end(), model_.indices.begin() + t * 3,
                  model_.indices.begin() + t * 3 + 3);
  }
}

}  // namespace bibo::scene
