#include "Crystal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/gtc/constants.hpp>

namespace bibo::ui {

using glm::mix;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using std::size_t;
using std::vector;

namespace {
using Polygon = vector<vec2>;  // convex, clockwise on the screen

// Towards the light
const vec2 kLight = glm::normalize(vec2(-0.45f, -1.0f));

vec4 Fade(vec4 color, float alpha) {
  color.a *= alpha;
  return color;
}

/**
 * The direction out of the polygon at the edge that begins at the corner
 */
vec2 Outwards(const Polygon& polygon, size_t corner) {
  vec2 edge = polygon[(corner + 1) % polygon.size()] - polygon[corner];
  return glm::normalize(vec2(edge.y, -edge.x));
}

/**
 * Moves every edge inwards (or outwards with a negative distance)
 */
Polygon Inset(const Polygon& polygon, float distance) {
  Polygon result;
  for (size_t i = 0; i < polygon.size(); ++i) {
    vec2 before = Outwards(polygon, (i + polygon.size() - 1) % polygon.size());
    vec2 after = Outwards(polygon, i);
    // Along the bisector, further at sharp corners
    vec2 bisector = before + after;
    result.push_back(polygon[i] -
                     bisector * (distance / (1.0f + glm::dot(before, after))));
  }
  return result;
}

/**
 * The part of the polygon where dot(normal, point) <= limit
 */
Polygon Clip(const Polygon& polygon, vec2 normal, float limit) {
  Polygon result;
  for (size_t i = 0; i < polygon.size(); ++i) {
    vec2 from = polygon[i], to = polygon[(i + 1) % polygon.size()];
    float from_side = glm::dot(normal, from) - limit;
    float to_side = glm::dot(normal, to) - limit;
    if (from_side <= 0.0f) {
      result.push_back(from);
    }
    if ((from_side < 0.0f && to_side > 0.0f) ||
        (from_side > 0.0f && to_side < 0.0f)) {
      result.push_back(mix(from, to, from_side / (from_side - to_side)));
    }
  }
  return result;
}

/**
 * @param color_at Color of a point
 */
template <typename ColorAt>
void Fill(Shape& shape, const Polygon& polygon, ColorAt color_at) {
  int first = static_cast<int>(shape.vertices.size());
  for (vec2 point : polygon) {
    shape.vertices.push_back({point, color_at(point)});
  }
  for (int i = 2; i < static_cast<int>(polygon.size()); ++i) {
    shape.indices.insert(shape.indices.end(),
                         {first, first + i - 1, first + i});
  }
}

/**
 * The strip between two polygons with the same number of corners
 * @param color_at (edge, whether the point is on the outer polygon, point)
 */
template <typename ColorAt>
void FillBetween(Shape& shape, const Polygon& outer, const Polygon& inner,
                 ColorAt color_at) {
  for (size_t i = 0; i < outer.size(); ++i) {
    size_t next = (i + 1) % outer.size();
    int first = static_cast<int>(shape.vertices.size());
    shape.vertices.push_back({outer[i], color_at(i, true, outer[i])});
    shape.vertices.push_back({outer[next], color_at(i, true, outer[next])});
    shape.vertices.push_back({inner[next], color_at(i, false, inner[next])});
    shape.vertices.push_back({inner[i], color_at(i, false, inner[i])});
    shape.indices.insert(shape.indices.end(), {first, first + 1, first + 2,
                                               first, first + 2, first + 3});
  }
}

/**
 * A random number from 0 to 1 that is always the same for a cell
 */
float RandomOf(int column, int row) {
  std::uint32_t hash = static_cast<std::uint32_t>(column) * 374761393u +
                       static_cast<std::uint32_t>(row) * 668265263u;
  hash = (hash ^ (hash >> 13)) * 1274126177u;
  return static_cast<float>((hash ^ (hash >> 16)) & 0xffffu) / 65535.0f;
}
}  // namespace

Shape BuildCrystal(vec2 size, const CrystalStyle& style) {
  Shape shape;
  if (size.x < 4.0f || size.y < 4.0f) {
    return shape;
  }
  const float point = std::clamp(style.point, 0.0f, 0.5f * size.x - 1.0f);
  const float bevel = std::clamp(style.bevel, 0.0f, 0.3f * size.y);
  const Polygon silhouette = {{point, 0.0f},           {size.x - point, 0.0f},
                              {size.x, 0.5f * size.y}, {size.x - point, size.y},
                              {point, size.y},         {0.0f, 0.5f * size.y}};
  // Half of the soft edge is inside of the size
  const Polygon outline = Inset(silhouette, 0.5f);
  const Polygon table = Inset(outline, bevel);

  auto glass = [&](vec2 position) {
    return mix(style.top, style.bottom,
               std::clamp(position.y / size.y, 0.0f, 1.0f));
  };
  // The cut edges reflect the light or lie in the shadow
  auto edge_color = [&](size_t edge, bool outer, vec2 position) {
    vec4 color = glass(position);
    float lit = glm::dot(Outwards(outline, edge), kLight);
    if (lit > 0.0f) {
      return mix(color, style.light, lit * (outer ? 0.75f : 0.35f));
    }
    vec4 dark(vec3(color) * 0.45f, std::min(1.0f, color.a * 1.25f));
    return mix(color, dark, -lit * (outer ? 0.9f : 0.5f));
  };
  FillBetween(shape, Inset(silhouette, -0.5f), outline,
              [&](size_t edge, bool outer, vec2 position) {
                vec4 color = edge_color(edge, true, position);
                return outer ? Fade(color, 0.0f) : color;
              });
  FillBetween(shape, outline, table, edge_color);
  Fill(shape, table, glass);

  // The points are cut at an angle: one towards the light, one away from it
  auto light = [&](float alpha) {
    return [&style, alpha](vec2) { return Fade(style.light, alpha); };
  };
  Fill(shape, Clip(table, vec2(1.0f, 0.0f), table[0].x), light(0.12f));
  Fill(shape, Clip(table, vec2(-1.0f, 0.0f), -table[1].x),
       [&](vec2) { return vec4(vec3(style.bottom) * 0.4f, 0.1f); });
  // Reflections run across it, brighter at the top
  const vec2 across = glm::normalize(vec2(1.0f, 0.55f));
  auto reflection = [&](float from, float to, float alpha) {
    Polygon band = Clip(Clip(table, -across, -from * size.x * across.x), across,
                        to * size.x * across.x);
    Fill(shape, band, [&](vec2 position) {
      return Fade(style.light, alpha * (1.0f - 0.75f * position.y / size.y));
    });
  };
  reflection(0.2f, 0.34f, 0.2f);
  reflection(0.365f, 0.39f, 0.26f);
  reflection(0.8f, 0.9f, 0.14f);

  // A thin line along the outline, like light caught in the edge of the glass
  FillBetween(shape, outline, Inset(outline, std::max(1.0f, 0.3f * bevel)),
              [&](size_t edge, bool, vec2) {
                float lit = glm::dot(Outwards(outline, edge), kLight);
                return Fade(style.light, 0.3f + 0.5f * std::max(lit, 0.0f));
              });
  return shape;
}

Shape BuildHoneycomb(vec2 size, vec4 color, float radius) {
  Shape shape;
  if (radius < 2.0f) {
    return shape;
  }
  const float column_width = std::sqrt(3.0f) * radius;
  const float row_height = 1.5f * radius;
  const float reach = glm::length(size);
  // From the lower right corner, where the comb is complete
  for (int row = 0; static_cast<float>(row) * row_height < size.y; ++row) {
    for (int column = 0; static_cast<float>(column) * column_width < size.x;
         ++column) {
      vec2 center = size - vec2((static_cast<float>(column) + 0.5f +
                                 (row % 2 == 1 ? 0.5f : 0.0f)) *
                                    column_width,
                                radius + static_cast<float>(row) * row_height);
      if (center.x < 0.5f * column_width || center.y < radius) {
        continue;
      }
      float closeness = 1.0f - glm::length(size - center) / reach;
      float random = RandomOf(column, row);
      float strength = closeness * closeness * (0.45f + 0.55f * random);

      Polygon cell;
      for (int i = 0; i < 6; ++i) {
        float angle = glm::radians(60.0f * static_cast<float>(i) - 90.0f);
        cell.push_back(center +
                       0.94f * radius * vec2(std::cos(angle), std::sin(angle)));
      }
      const Polygon wall = Inset(cell, std::max(1.0f, 0.06f * radius));
      FillBetween(shape, cell, wall, [&](size_t edge, bool outer, vec2) {
        float lit = 0.6f + 0.4f * glm::dot(Outwards(cell, edge), kLight);
        return Fade(color, strength * lit * (outer ? 0.5f : 1.0f));
      });
      // The honey collects at the bottom of the cell
      float honey = random > 0.35f ? strength * (random - 0.2f) : 0.0f;
      Fill(shape, wall, [&](vec2 position) {
        float down = 0.5f + 0.5f * (position.y - center.y) / radius;
        return Fade(color, honey * (0.25f + 0.75f * down));
      });
    }
  }
  return shape;
}

}  // namespace bibo::ui
