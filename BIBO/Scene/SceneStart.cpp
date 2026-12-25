#include "SceneStart.hpp"

#include <cmath>
#include <sstream>

namespace bibo::scene {

namespace {
const char* const kPlaceName = "place";  // x z direction_x direction_z hour
}  // namespace

SceneStart SceneStart::Load(const SaveFile& file) {
  SceneStart start;
  start.kind = Kind::kOpening;
  // (as a text: the numbers of a save file are never negative)
  std::istringstream place(file.Get(kPlaceName));
  glm::vec2 position, direction;
  float hour = 0.0f;
  place >> position.x >> position.y >> direction.x >> direction.y >> hour;
  if (place.fail() || !std::isfinite(position.x) ||
      !std::isfinite(position.y) || !std::isfinite(hour) || hour < 0.0f ||
      !(glm::length(direction) > 0.5f) || !(glm::length(direction) < 2.0f)) {
    return start;
  }
  start.kind = Kind::kPlace;
  start.position = position;
  start.direction = glm::normalize(direction);
  start.hour = hour;
  return start;
}

void SceneStart::Save(SaveFile& file) const {
  if (kind != Kind::kPlace) {
    return;
  }
  std::ostringstream place;
  place << position.x << ' ' << position.y << ' ' << direction.x << ' '
        << direction.y << ' ' << hour;
  file.Set(kPlaceName, place.str());
}

}  // namespace bibo::scene
