#ifndef BIBO_SCENE_MESHSHAPES_HPP_
#define BIBO_SCENE_MESHSHAPES_HPP_
#include <cmath>
#include <cstdint>
#include <glm/glm.hpp>

#include "../Util/Math.hpp"
#include "../World/MeshBuilder.hpp"

namespace bibo {
namespace scene {
/**
 * Ellipsoid made of rings of latitude, the color may change with the direction
 * from the center
 */
template <typename ColorFunction>
void AddEllipsoid(world::MeshBuilder& builder, glm::vec3 center,
                  glm::vec3 radii, int longitude, int latitude,
                  world::VegetationMaterial material, ColorFunction color) {
  std::uint32_t first =
      static_cast<std::uint32_t>(builder.mesh.vertices.size());
  for (int i = 0; i <= latitude; ++i) {
    float polar =
        math::kPi * static_cast<float>(i) / static_cast<float>(latitude);
    for (int j = 0; j <= longitude; ++j) {
      float azimuth = 2.0f * math::kPi * static_cast<float>(j % longitude) /
                      static_cast<float>(longitude);
      glm::vec3 direction(std::sin(polar) * std::cos(azimuth), std::cos(polar),
                          std::sin(polar) * std::sin(azimuth));
      // darker underneath
      float occlusion = glm::mix(0.6f, 1.0f, 0.5f + 0.5f * direction.y);
      builder.Add(center + direction * radii, direction / radii,
                  glm::vec2(0.0f), color(direction), material, 0.0f, 0.0f,
                  occlusion);
    }
  }
  for (int i = 0; i < latitude; ++i) {
    for (int j = 0; j < longitude; ++j) {
      std::uint32_t a = first + i * (longitude + 1) + j;
      std::uint32_t b = a + longitude + 1;
      builder.Quad(a, b, b + 1, a + 1);
    }
  }
}

inline void AddEllipsoid(world::MeshBuilder& builder, glm::vec3 center,
                         glm::vec3 radii, int longitude, int latitude,
                         world::VegetationMaterial material, glm::vec3 color) {
  AddEllipsoid(builder, center, radii, longitude, latitude, material,
               [color](glm::vec3) { return color; });
}
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_MESHSHAPES_HPP_
