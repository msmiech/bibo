#include "WaterRipples.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace bibo::world {

namespace {
// The window moves in steps of this many cells (not every frame)
const int kMoveStep = 8;
// How fast the ripples fade (1/s): how fast they slow down and how fast the
// water goes back to its level
const float kDamping = 0.35f, kSettling = 0.15f;
// The ripples run at their full speed where the water is this deep
const float kFullSpeedDepth = 0.5f;
// Width of the border of the window where the ripples are swallowed (cells)
const int kBorder = 12;
// Steps per update at most (the simulation falls behind instead of taking
// longer and longer)
const int kMaxSteps = 6;
// Water that is lower and slower than this does not move any more
const float kStillHeight = 2e-5f, kStillSpeed = 2e-4f;
}  // namespace

WaterRipples::WaterRipples(int resolution, float cell_size, Depth depth)
    : resolution_(resolution),
      cell_size_(cell_size),
      depth_(std::move(depth)),
      height_(static_cast<std::size_t>(resolution) * resolution, 0.0f),
      velocity_(height_.size(), 0.0f),
      wet_(height_.size(), 0.0f),
      edge_(resolution, 1.0f),
      moving_rows_(resolution, 0) {
  for (int i = 0; i < resolution_; ++i) {
    float inside = static_cast<float>(std::min(i, resolution_ - 1 - i)) /
                   static_cast<float>(kBorder);
    float outside = 1.0f - std::min(inside, 1.0f);
    edge_[i] = 1.0f - 0.25f * outside * outside;
  }
}

glm::vec2 WaterRipples::CellCenter(int column, int row) const {
  return (glm::vec2(origin_ + glm::ivec2(column, row)) + 0.5f) * cell_size_;
}

float WaterRipples::Wetness(glm::vec2 position) const {
  float t = std::clamp(depth_(position) / kFullSpeedDepth, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

void WaterRipples::MoveWindow(glm::ivec2 origin) {
  // Where a cell was before, outside of the old window if it is new
  glm::ivec2 shift = placed_ ? origin - origin_ : glm::ivec2(resolution_);
  origin_ = origin;
  placed_ = true;
  std::vector<float> moved(height_.size());
  auto move = [&](std::vector<float>& values, bool is_wetness) {
    for (int row = 0; row < resolution_; ++row) {
      int from_row = row + shift.y;
      for (int column = 0; column < resolution_; ++column) {
        int from_column = column + shift.x;
        bool known = from_row >= 0 && from_row < resolution_ &&
                     from_column >= 0 && from_column < resolution_;
        std::size_t to = static_cast<std::size_t>(row) * resolution_ + column;
        if (known) {
          moved[to] = values[static_cast<std::size_t>(from_row) * resolution_ +
                             from_column];
        } else {
          moved[to] = is_wetness ? Wetness(CellCenter(column, row)) : 0.0f;
        }
      }
    }
    values.swap(moved);
  };
  move(wet_, true);
  if (!calm_) {
    move(height_, false);
    move(velocity_, false);
    // Step does not compute the outermost cells: ripples that were moved there
    // would stay forever and keep the water next to them moving
    const std::size_t n = resolution_, last = n * (n - 1);
    for (std::vector<float>* values : {&height_, &velocity_}) {
      for (std::size_t i = 0; i < n; ++i) {
        (*values)[i] = (*values)[last + i] = 0.0f;
        (*values)[i * n] = (*values)[i * n + n - 1] = 0.0f;
      }
    }
    std::fill(moving_rows_.begin(), moving_rows_.end(), 1);
    ++version_;
  }
}

void WaterRipples::Disturb(glm::vec2 position, float radius, float amount) {
  if (!placed_) {
    Update(0.0f, position);
  }
  const float reach = 2.5f * radius;
  glm::vec2 low = (position - reach) / cell_size_ - glm::vec2(origin_);
  glm::vec2 high = (position + reach) / cell_size_ - glm::vec2(origin_);
  int first_column = std::max(static_cast<int>(std::floor(low.x)), 1);
  int first_row = std::max(static_cast<int>(std::floor(low.y)), 1);
  int last_column =
      std::min(static_cast<int>(std::ceil(high.x)), resolution_ - 2);
  int last_row = std::min(static_cast<int>(std::ceil(high.y)), resolution_ - 2);
  bool changed = false;
  for (int row = first_row; row <= last_row; ++row) {
    for (int column = first_column; column <= last_column; ++column) {
      glm::vec2 offset = (CellCenter(column, row) - position) / radius;
      float r2 = glm::dot(offset, offset);
      std::size_t i = static_cast<std::size_t>(row) * resolution_ + column;
      // A dent with a rim around it that holds the water of the dent
      float dent = amount * (1.0f - r2) * std::exp(-r2) * wet_[i];
      if (dent != 0.0f) {
        height_[i] = std::clamp(height_[i] - dent, -kMaxHeight, kMaxHeight);
        moving_rows_[row] = 1;
        changed = true;
      }
    }
  }
  if (changed) {
    calm_ = false;
    ++version_;
  }
}

void WaterRipples::Update(float time_delta, glm::vec2 center) {
  glm::vec2 middle =
      (glm::vec2(origin_) + 0.5f * static_cast<float>(resolution_)) *
      cell_size_;
  float step = static_cast<float>(kMoveStep) * cell_size_;
  glm::vec2 off = glm::abs(center - middle);
  if (!placed_ || std::max(off.x, off.y) > step) {
    MoveWindow(glm::ivec2(glm::floor(center / step + 0.5f)) * kMoveStep -
               resolution_ / 2);
  }
  pending_time_ += std::max(time_delta, 0.0f);
  int steps = static_cast<int>(pending_time_ / kStep);
  pending_time_ -= static_cast<float>(steps) * kStep;
  for (int i = 0; i < std::min(steps, kMaxSteps) && !calm_; ++i) {
    Step();
  }
}

void WaterRipples::Step() {
  const int n = resolution_;
  const float coupling = kSpeed * kSpeed * kStep / (cell_size_ * cell_size_);
  const float damping = std::exp(-kDamping * kStep);
  const float settling = 1.0f - kSettling * kStep;
  // Only the rows where the water moves, and the ones next to them (the
  // ripples get one cell further with every step)
  std::vector<unsigned char>& work = work_rows_;
  work.assign(n, 0);
  for (int row = 1; row < n - 1; ++row) {
    work[row] =
        moving_rows_[row - 1] | moving_rows_[row] | moving_rows_[row + 1];
  }
  // The water rises where it is lower than around it. It is not pulled by the
  // land next to it: the shore throws the ripples back.
  for (int row = 1; row < n - 1; ++row) {
    if (!work[row]) {
      continue;
    }
    const float* h = &height_[static_cast<std::size_t>(row) * n];
    const float* wet = &wet_[static_cast<std::size_t>(row) * n];
    float* v = &velocity_[static_cast<std::size_t>(row) * n];
    for (int column = 1; column < n - 1; ++column) {
      float here = h[column];
      float pull = wet[column - 1] * (h[column - 1] - here) +
                   wet[column + 1] * (h[column + 1] - here) +
                   wet[column - n] * (h[column - n] - here) +
                   wet[column + n] * (h[column + n] - here);
      v[column] = (v[column] + coupling * wet[column] * pull) * damping;
    }
  }
  bool moving = false;
  for (int row = 1; row < n - 1; ++row) {
    if (!work[row]) {
      continue;
    }
    float* h = &height_[static_cast<std::size_t>(row) * n];
    float* v = &velocity_[static_cast<std::size_t>(row) * n];
    bool row_moving = false;
    for (int column = 1; column < n - 1; ++column) {
      float fade = edge_[row] * edge_[column];
      float speed = v[column] * fade;
      float height = std::clamp((h[column] + speed * kStep) * settling * fade,
                                -kMaxHeight, kMaxHeight);
      // What is too small to see is gone (numbers that get smaller and smaller
      // would also get slower and slower to compute)
      if (std::abs(height) < kStillHeight && std::abs(speed) < kStillSpeed) {
        height = speed = 0.0f;
      } else {
        row_moving = true;
      }
      h[column] = height;
      v[column] = speed;
    }
    moving_rows_[row] = row_moving;
    moving = moving || row_moving;
  }
  calm_ = !moving;
  ++version_;
}

float WaterRipples::HeightAt(glm::vec2 position) const {
  glm::vec2 cell = position / cell_size_ - glm::vec2(origin_) - 0.5f;
  float last = static_cast<float>(resolution_ - 1);
  if (!placed_ || cell.x < 0.0f || cell.y < 0.0f || cell.x >= last ||
      cell.y >= last) {
    return 0.0f;
  }
  int column = static_cast<int>(cell.x), row = static_cast<int>(cell.y);
  float fx = cell.x - static_cast<float>(column);
  float fz = cell.y - static_cast<float>(row);
  const float* at =
      &height_[static_cast<std::size_t>(row) * resolution_ + column];
  return glm::mix(glm::mix(at[0], at[1], fx),
                  glm::mix(at[resolution_], at[resolution_ + 1], fx), fz);
}

}  // namespace bibo::world
