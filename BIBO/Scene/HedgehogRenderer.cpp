#include "HedgehogRenderer.hpp"

namespace bibo::scene {

namespace {
FurryRenderer::Strands HedgehogStrands() {
  return {.fur_count = HedgehogRenderer::kFurCount,
          .spine_count = HedgehogRenderer::kSpineCount,
          .spine_length = HedgehogRenderer::kSpineLength,
          .spine_width = HedgehogRenderer::kSpineWidth,
          .fur_seed = 78,
          .spine_seed = 77};
}

FurryRenderer::Bounds HedgehogBounds() {
  return {.center = glm::vec3(0.0f, kHedgehogBodyHeight, 0.0f),
          .radius = 0.75f};
}
}  // namespace

HedgehogRenderer::HedgehogRenderer(const FurShaders& shaders, std::size_t count)
    : FurryRenderer(shaders, HedgehogModel::Build(), count, HedgehogStrands(),
                    HedgehogBounds()) {}

}  // namespace bibo::scene
