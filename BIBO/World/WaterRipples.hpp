#ifndef BIBO_WORLD_WATERRIPPLES_HPP_
#define BIBO_WORLD_WATERRIPPLES_HPP_
#include <functional>
#include <glm/glm.hpp>
#include <vector>

namespace bibo {
namespace world {
/**
 * Ripples on the water around the bear: rings where something falls into the
 * water, the wake of a swimmer. A height field that follows the wave equation
 * on a square grid (a window of the water surface that moves with its center),
 * small enough to be computed on one thread in a fraction of a millisecond.
 * The ripples run slower where the water is shallow, are thrown back by the
 * shore and fade out; calm water costs nothing.
 */
class WaterRipples {
 public:
  /**
   * How deep the calm water is at a position (x, z), negative on land
   */
  using Depth = std::function<float(glm::vec2)>;

  // How fast the ripples run in deep water (m/s)
  static constexpr float kSpeed = 2.4f;
  // Fixed time step of the simulation (the same ripples at every frame rate)
  static constexpr float kStep = 1.0f / 60.0f;
  // The ripples are never higher (or lower) than this
  static constexpr float kMaxHeight = 0.3f;

  /**
   * @param resolution Cells per side of the window
   * @param cell_size Of a cell (m)
   */
  WaterRipples(int resolution, float cell_size, Depth depth);

  /**
   * Something pushes the water down (e.g. it falls in): a dent with a rim of
   * the same volume around it, which spreads as rings
   * @param radius Of the dent
   * @param amount How deep it is (negative: the water is lifted)
   */
  void Disturb(glm::vec2 position, float radius, float amount);
  /**
   * Lets the time pass
   * @param center The window is moved here (in steps of a few cells, the
   * ripples stay where they are in the world; far away they are gone)
   */
  void Update(float time_delta, glm::vec2 center);

  /**
   * @return Height of the ripples at a position (x, z), 0 outside of the
   * window
   */
  float HeightAt(glm::vec2 position) const;
  /**
   * @return true if there are no ripples
   */
  bool IsCalm() const { return calm_; }
  /**
   * @return Counts up whenever the heights or the place of the window changed
   * (e.g. to upload them only then)
   */
  unsigned GetVersion() const { return version_; }
  /**
   * Heights of the cells, row by row along z
   */
  const std::vector<float>& GetHeights() const { return height_; }
  int GetResolution() const { return resolution_; }
  float GetCellSize() const { return cell_size_; }
  /**
   * Corner of the window in the world (x, z)
   */
  glm::vec2 GetOrigin() const { return glm::vec2(origin_) * cell_size_; }
  float GetSize() const { return static_cast<float>(resolution_) * cell_size_; }

 private:
  void MoveWindow(glm::ivec2 origin);
  void Step();
  glm::vec2 CellCenter(int column, int row) const;
  float Wetness(glm::vec2 position) const;

  int resolution_;
  float cell_size_;
  Depth depth_;
  glm::ivec2 origin_ = glm::ivec2(0);  // of the window, in cells
  bool placed_ = false;
  // Per cell: height, how fast it rises, and how well the water moves there (1
  // deep, less where it is shallow, 0 on land)
  std::vector<float> height_, velocity_, wet_;
  std::vector<float> edge_;  // the ripples fade out at the border of the window
  // Per row: the water moves there (only these rows and their neighbors are
  // computed), and the rows of the current step
  std::vector<unsigned char> moving_rows_, work_rows_;
  float pending_time_ = 0.0f;
  bool calm_ = true;
  unsigned version_ = 0;
};
}  // namespace world
}  // namespace bibo

#endif  // BIBO_WORLD_WATERRIPPLES_HPP_
