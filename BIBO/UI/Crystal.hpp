#ifndef BIBO_UI_CRYSTAL_HPP_
#define BIBO_UI_CRYSTAL_HPP_
#include <glm/glm.hpp>
#include <vector>

/**
 * The shapes of the menus that the style sheets cannot describe: long hexagons
 * cut like a crystal and honeycombs. Only the geometry (triangles with a color
 * per vertex, y points down), CrystalDecorators.hpp draws it.
 */
namespace bibo::ui {
struct ShapeVertex {
  glm::vec2 position;
  glm::vec4 color;  // 0 to 1, not premultiplied
};

struct Shape {
  std::vector<ShapeVertex> vertices;
  std::vector<int> indices;  // three per triangle
};

struct CrystalStyle {
  glm::vec4 top;     // color of the glass at the upper edge
  glm::vec4 bottom;  // and at the lower one
  glm::vec4 light;   // the edges and reflections that catch the light
  float point = 0;   // how far the points stick out at the left and right
  float bevel = 0;   // width of the cut edges
};

/**
 * A long hexagon with a point at the left and the right. The light comes from
 * above, a bit from the left: the cut edges there are bright, the lower ones
 * dark. It fades out over a pixel around it (instead of a jagged edge).
 */
Shape BuildCrystal(glm::vec2 size, const CrystalStyle& style);

/**
 * The cells of a honeycomb that fit into the size as a whole, some of them
 * filled with honey. They fade out from the lower right corner to the upper
 * left one.
 * @param radius From the center of a cell to its corners
 */
Shape BuildHoneycomb(glm::vec2 size, glm::vec4 color, float radius);
}  // namespace bibo::ui

#endif  // BIBO_UI_CRYSTAL_HPP_
