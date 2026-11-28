#ifndef BIBO_WORLD_GROUNDFOG_HPP_
#define BIBO_WORLD_GROUNDFOG_HPP_
#include <glm/glm.hpp>
#include <vector>

#include "../Render/FrameUniforms.hpp"
#include "FoliageInteraction.hpp"

namespace bibo {
namespace world {
/**
 * Mist that lies low over the ground: it fills the hollows, the floor of the
 * race track and the shores like a liquid with a level top (steep walls stick
 * out of it), there is less of it on the slopes and none on the high
 * mountains, over the open sea and in the caves (Amount and Top, the height of
 * its top is a texture with the same view of the island as the world map). It
 * rolls slowly with the wind.
 *
 * The bear and the animals stir it up: around the bear a small field of the
 * moving fog (velocity, how much of it is pushed away, how much it is churned)
 * is simulated on the graphics card (GroundFogRenderer), it follows the bear in
 * whole texels. A body pushes the fog out of its way and drags it along, so a
 * running bear leaves a wake of thin, swirling mist that flows back in after a
 * few seconds. This class follows the bodies and chooses the field; the
 * renderer (render::Renderer) marches the fog through the depth of the frame at
 * half the resolution.
 */
class GroundFog {
 public:
  // Texels of the field per side and the world units it covers
  static constexpr int kFieldTexels = 128;
  static constexpr float kFieldExtent = 48.0f;
  // At most this many bodies stir the fog (the closest to the bear)
  static constexpr int kMaxStirrers = 8;
  // Thickness of the fog: extinction per unit deep in it, the height of its top
  // above the lowest ground around where a place has the most fog, how far the
  // top is soft (it rolls down by up to 0.6 of that), and how far from the
  // camera it is drawn (it fades out before that)
  static constexpr float kDensity = 0.3f;
  static constexpr float kTopHeight = 2.2f;
  static constexpr float kLayerHeight = 1.0f;
  static constexpr float kDrawDistance = 90.0f;

  /**
   * A body that stirs the fog
   */
  struct Stirrer {
    glm::vec3 center = glm::vec3(0.0f);
    float radius = 0.0f;
    glm::vec2 velocity = glm::vec2(0.0f);  // xz, units per second
  };

  /**
   * Follows the bodies and the bear (the field is centered on it)
   * @param bodies The same body at the same index in every frame, like
   * FoliageInteraction::Update
   */
  void Update(float time_delta,
              const std::vector<FoliageInteraction::Body>& bodies,
              glm::vec3 bear);
  /**
   * The density, the height of the layer and the field into ground_fog and
   * ground_fog_field
   */
  void FillFrameUniforms(render::FrameUniforms& uniforms) const;

  /**
   * World position (xz) of the corner of the field, a multiple of a texel
   */
  glm::vec2 GetFieldOrigin() const { return field_origin_; }
  /**
   * The bodies in the field, the closest to the bear first (at most
   * kMaxStirrers)
   */
  const std::vector<Stirrer>& GetStirrers() const { return stirrers_; }
  /**
   * @return The time the simulation of the field has to catch up (the time of
   * the updates since it was taken last)
   */
  float TakeStepTime();

  /**
   * How much fog a place of the island has (0 to 1)
   * @param height Of the ground
   * @param surroundings Average height of the ground around it (a few dozen
   * units): the fog gathers where the ground is lower
   * @param inland Distance from the coast, negative on the sea
   * @param sea_level Of the water
   * @param under_roof A cave roof is above the ground
   */
  static float Amount(float height, float surroundings, float inland,
                      float sea_level, bool under_roof);
  /**
   * The average of the heights of a square grid within a square of radius
   * cells around every cell (a box blur, the border cells repeat outwards)
   * @param heights size * size, row by row
   */
  static std::vector<float> Surroundings(const std::vector<float>& heights,
                                         int size, int radius);
  /**
   * The lowest of the heights of a square grid within a square of radius cells
   * around every cell
   */
  static std::vector<float> Lowest(const std::vector<float>& heights, int size,
                                   int radius);
  /**
   * The height of the top of the fog layer over a place: the mist fills the
   * hollows like a liquid, its top is level and steep walls stick out of it
   * @param lowest The lowest ground around the place (a few units)
   * @param amount How much fog the place has (Amount), 0: the top is at the
   * ground, no fog
   */
  static float Top(float lowest, float amount) {
    return lowest + kTopHeight * amount;
  }

 private:
  struct Tracked {
    glm::vec3 position = glm::vec3(0.0f);
    glm::vec2 velocity = glm::vec2(0.0f);
    bool valid = false;
  };

  std::vector<Tracked> tracked_;
  std::vector<Stirrer> stirrers_;
  glm::vec2 field_origin_ = glm::vec2(0.0f);
  float step_time_ = 0.0f;
};
}  // namespace world
}  // namespace bibo

#endif  // BIBO_WORLD_GROUNDFOG_HPP_
