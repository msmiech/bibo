#include "WaterMesh.hpp"

#include <cmath>

namespace bibo::world::water_mesh {

std::vector<Level> PlaceLevels(glm::vec2 camera, float finest_cell, int count) {
  std::vector<Level> levels(count);
  float cell = finest_cell;
  for (int i = 0; i < count; ++i, cell *= 2.0f) {
    levels[i].cell_size = cell;
    levels[i].center = glm::floor(camera / (2.0f * cell)) * (2.0f * cell);
    if (i > 0) {
      // The level inside moves in steps of one cell of this level
      levels[i].hole_offset = glm::ivec2(
          glm::round((levels[i - 1].center - levels[i].center) / cell));
    }
  }
  return levels;
}

std::vector<std::uint32_t> GridIndices(int cells, bool with_hole,
                                       glm::ivec2 hole_offset) {
  std::vector<std::uint32_t> indices;
  indices.reserve(static_cast<std::size_t>(cells) * cells * 6);
  const glm::ivec2 hole_start = glm::ivec2(cells / 4) + hole_offset;
  const int hole_cells = cells / 2;
  const std::uint32_t row_size = static_cast<std::uint32_t>(cells) + 1;
  for (int row = 0; row < cells; ++row) {
    for (int column = 0; column < cells; ++column) {
      if (with_hole && column >= hole_start.x &&
          column < hole_start.x + hole_cells && row >= hole_start.y &&
          row < hole_start.y + hole_cells) {
        continue;
      }
      std::uint32_t corner = static_cast<std::uint32_t>(row) * row_size +
                             static_cast<std::uint32_t>(column);
      indices.insert(indices.end(),
                     {corner, corner + row_size, corner + 1, corner + 1,
                      corner + row_size, corner + row_size + 1});
    }
  }
  return indices;
}

}  // namespace bibo::world::water_mesh
