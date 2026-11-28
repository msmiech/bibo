#ifndef BIBO_WORLD_WATERMESH_HPP_
#define BIBO_WORLD_WATERMESH_HPP_
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

namespace bibo {
namespace world {
/**
 * The mesh of the water surface: square grids around the camera, each with
 * cells twice as large as the one inside of it and a hole where that one is
 * (a geometry clipmap), so the waves have small triangles close to the camera
 * and large ones far away. Every level moves in steps of two of its cells, so
 * its vertices stay where they are on the waves (no flickering) and lie on the
 * vertices of the next level.
 */
namespace water_mesh {
struct Level {
  glm::vec2 center;  // of its grid (x, z)
  float cell_size = 1.0f;
  // Where the hole for the level inside is: this many cells (0 or 1 along each
  // axis) off the middle. The finest level has no hole.
  glm::ivec2 hole_offset = glm::ivec2(0);
};

/**
 * @param camera Position of the camera (x, z)
 * @param finest_cell Cell size of the first level
 * @return The levels around the camera, the finest one first
 */
std::vector<Level> PlaceLevels(glm::vec2 camera, float finest_cell, int count);

/**
 * Triangles of a grid of cells x cells cells whose vertices are numbered row
 * by row (cells + 1 per row)
 * @param cells Per side, a multiple of 4
 * @param with_hole Leaves out the cells in the middle (half of the cells per
 * side), moved by hole_offset cells
 */
std::vector<std::uint32_t> GridIndices(int cells, bool with_hole,
                                       glm::ivec2 hole_offset);
}  // namespace water_mesh
}  // namespace world
}  // namespace bibo

#endif  // BIBO_WORLD_WATERMESH_HPP_
