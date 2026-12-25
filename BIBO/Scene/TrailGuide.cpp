#include "TrailGuide.hpp"

#include <algorithm>
#include <cstddef>

namespace bibo::scene {

using glm::vec2;

TrailGuide::TrailGuide(const std::vector<glm::vec3>& points) {
  for (const glm::vec3& point : points) {
    const vec2 at(point.x, point.z);
    const float step = points_.empty() ? 0.0f : distance(points_.back(), at);
    if (!points_.empty() && step < 1e-3f) {
      continue;  // the end of a part of the path is the start of the next one
    }
    ends_.push_back(ends_.empty() ? 0.0f : ends_.back() + step);
    points_.push_back(at);
  }
}

void TrailGuide::Update(vec2 bear) {
  float closest = kReach;
  float along = along_;
  for (std::size_t i = 0; i < points_.size(); ++i) {
    const float away = distance(points_[i], bear);
    if (away < closest) {
      closest = away;
      along = ends_[i];
    }
  }
  along_ = std::max(along_, along);
}

float TrailGuide::GetProgress() const {
  return GetLength() > 0.0f ? along_ / GetLength() : 1.0f;
}

vec2 TrailGuide::PointAt(float along, float offset) const {
  if (points_.size() < 2) {
    return points_.empty() ? vec2(0.0f) : points_.front();
  }
  along = std::clamp(along, 0.0f, GetLength());
  std::size_t next = 1;
  while (next + 1 < points_.size() && ends_[next] < along) {
    ++next;
  }
  const vec2 from = points_[next - 1], to = points_[next];
  const float length = ends_[next] - ends_[next - 1];
  const vec2 forward = (to - from) / length;
  const vec2 right(-forward.y, forward.x);
  return from + forward * (along - ends_[next - 1]) + right * offset;
}

}  // namespace bibo::scene
