#ifndef BIBO_SCENE_TREASUREMESHES_HPP_
#define BIBO_SCENE_TREASUREMESHES_HPP_
#include "../World/VegetationMeshes.hpp"
#include "CreatureMeshes.hpp"

namespace bibo {
namespace scene {
/**
 * The models of what there is to find on the island and in the sea:
 * CreatureModel::kHoneycomb and the ones after it, see BuildCreatureModel
 */
world::VegetationMesh BuildTreasureModel(CreatureModel model);
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_TREASUREMESHES_HPP_
