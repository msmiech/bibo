#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <glm/glm.hpp>
#include <vector>

#include "UI/Crystal.hpp"

using bibo::ui::BuildCrystal;
using bibo::ui::BuildHoneycomb;
using bibo::ui::CrystalStyle;
using bibo::ui::Shape;
using bibo::ui::ShapeVertex;
using glm::vec2;
using glm::vec4;

namespace {
const CrystalStyle kAmber = {.top = vec4(1.0f, 0.7f, 0.2f, 0.5f),
                             .bottom = vec4(0.5f, 0.2f, 0.0f, 0.7f),
                             .light = vec4(1.0f, 1.0f, 0.8f, 1.0f),
                             .point = 20.0f,
                             .bevel = 4.0f};

float Cross(vec2 a, vec2 b) { return a.x * b.y - a.y * b.x; }

/**
 * Whether a triangle of the shape that can be seen covers the point
 */
bool Covers(const Shape& shape, vec2 point) {
  for (std::size_t i = 0; i < shape.indices.size(); i += 3) {
    const ShapeVertex* corners[3];
    float alpha = 0.0f;
    for (int j = 0; j < 3; ++j) {
      corners[j] = &shape.vertices[shape.indices[i + j]];
      alpha = std::max(alpha, corners[j]->color.a);
    }
    bool left = false, right = false;
    for (int j = 0; j < 3; ++j) {
      vec2 from = corners[j]->position, to = corners[(j + 1) % 3]->position;
      float side = Cross(to - from, point - from);
      left = left || side < 0.0f;
      right = right || side > 0.0f;
    }
    if (!(left && right) && alpha > 0.0f) {
      return true;
    }
  }
  return false;
}

/**
 * Every triangle exists and nothing is drawn outside of the size (a soft edge
 * of half a pixel is)
 */
void CheckValid(const Shape& shape, vec2 size) {
  REQUIRE(shape.indices.size() % 3 == 0);
  CHECK(std::ranges::all_of(shape.indices, [&](int index) {
    return index >= 0 && index < static_cast<int>(shape.vertices.size());
  }));
  for (const ShapeVertex& vertex : shape.vertices) {
    vec2 position = vertex.position;
    CHECK((position.x > -2.0f && position.x < size.x + 2.0f));
    CHECK((position.y > -2.0f && position.y < size.y + 2.0f));
    CHECK((vertex.color.a >= 0.0f && vertex.color.a <= 1.0f));
  }
}
}  // namespace

TEST_CASE("A crystal is a long hexagon with points at the sides", "[menu]") {
  const vec2 size(300.0f, 60.0f);
  const Shape crystal = BuildCrystal(size, kAmber);
  CheckValid(crystal, size);
  // The middle, the points and the edges between them
  CHECK(Covers(crystal, vec2(150.0f, 30.0f)));
  CHECK(Covers(crystal, vec2(2.0f, 30.0f)));
  CHECK(Covers(crystal, vec2(298.0f, 30.0f)));
  CHECK(Covers(crystal, vec2(150.0f, 1.5f)));
  // Not the corners of the element
  CHECK_FALSE(Covers(crystal, vec2(2.0f, 2.0f)));
  CHECK_FALSE(Covers(crystal, vec2(298.0f, 58.0f)));
}

TEST_CASE("A crystal of any size can be drawn", "[menu]") {
  for (vec2 size : {vec2(0.0f), vec2(3.0f, 50.0f), vec2(20.0f, 8.0f),
                    vec2(30.0f, 90.0f), vec2(4000.0f, 200.0f)}) {
    CAPTURE(size.x, size.y);
    CheckValid(BuildCrystal(size, kAmber), size);
  }
}

TEST_CASE("The cells of a honeycomb are whole and fade out", "[menu]") {
  const vec2 size(400.0f, 300.0f);
  const Shape comb = BuildHoneycomb(size, vec4(1.0f), 20.0f);
  REQUIRE_FALSE(comb.vertices.empty());
  float at_corner = 0.0f, far_away = 0.0f;
  for (const ShapeVertex& vertex : comb.vertices) {
    vec2 position = vertex.position;
    // Not cut off at the edge
    CHECK((position.x >= 0.0f && position.x <= size.x));
    CHECK((position.y >= 0.0f && position.y <= size.y));
    float& brightest = glm::length(size - position) < 100.0f ? at_corner
                       : glm::length(position) < 100.0f      ? far_away
                                                             : at_corner;
    brightest = std::max(brightest, vertex.color.a);
  }
  CHECK(far_away < 0.25f * at_corner);

  // The same cells every time: the menu does not flicker when it is laid out
  // again
  const Shape again = BuildHoneycomb(size, vec4(1.0f), 20.0f);
  CHECK(std::ranges::equal(comb.vertices, again.vertices,
                           [](const ShapeVertex& a, const ShapeVertex& b) {
                             return a.position == b.position &&
                                    a.color == b.color;
                           }));
  CHECK(BuildHoneycomb(vec2(10.0f), vec4(1.0f), 20.0f).vertices.empty());
}
