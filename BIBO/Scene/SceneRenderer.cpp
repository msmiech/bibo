#include "SceneRenderer.hpp"

#include <algorithm>
#include <cmath>

#include "../World/World.hpp"
#include "BadgerModel.hpp"
#include "BeaverModel.hpp"
#include "RaccoonModel.hpp"
#include "SquirrelModel.hpp"

namespace bibo::scene {

using glm::mat4;
using glm::quat;
using glm::vec3;
using glm::vec4;
using resources::Model;
using std::make_unique;
using std::unique_ptr;
using std::vector;

namespace {
const std::size_t kBeaverFurCount = 16000;
const std::size_t kChonkFurCount = 16000, kFanFurCount = 9000;
const std::size_t kSquirrelFurCount = 7000, kBadgerFurCount = 12000;

// Where a wild animal is in this frame (hidden while it is away)
template <typename Animal>
void PlaceAnimal(const Animal& animal, FurryRenderer& renderer,
                 std::size_t index) {
  if (animal.IsVisible()) {
    renderer.SetPose(index, animal.GetPose());
  } else {
    renderer.SetHidden(index);
  }
}

/**
 * @param first The index of the first animal in the renderer
 */
template <typename Animal>
void PlaceAnimals(const std::vector<Animal>& animals, FurryRenderer& renderer,
                  std::size_t first = 0) {
  for (std::size_t i = 0; i < animals.size(); ++i) {
    PlaceAnimal(animals[i], renderer, first + i);
  }
}

// The skinned vertices of a bear to its renderer (when they changed)
template <typename Skinned>
void UploadSkin(const Skinned& skinned, BearRenderer& renderer,
                unsigned int& uploaded) {
  if (uploaded != skinned.GetVersion()) {
    renderer.Upload(skinned.GetPositions(), skinned.GetNormals(),
                    skinned.GetFurOffsets(), skinned.GetCombDirections());
    uploaded = skinned.GetVersion();
  }
}
}  // namespace

SceneRenderer::SceneRenderer(Shader* main_shader, Camera& camera,
                             world::World& world, const Actors& actors,
                             const Adventure& adventure,
                             const vector<unique_ptr<Geometry>>& geometries,
                             const vector<unique_ptr<Geometry>>& arrows)
    : main_shader_(main_shader),
      camera_(camera),
      world_(world),
      actors_(actors),
      adventure_(adventure),
      geometries_(geometries),
      arrows_(arrows) {
  depth_shader_ = make_unique<Shader>("Shader/depth_shader.vert",
                                      "Shader/depth_shader.frag");
  light_shader_ = make_unique<Shader>("Shader/light_source_shader.vert",
                                      "Shader/light_source_shader.frag");
  bear_renderer_ = make_unique<BearRenderer>(
      fur_shaders_, actors.GetBear().GetModel(), Bear::kStrandCount);
  creatures_ = make_unique<CreatureRenderer>();
  effects_renderer_ = make_unique<EffectsRenderer>();
  hedgehog_renderer_ =
      make_unique<HedgehogRenderer>(fur_shaders_, actors.GetHedgehogs().size());

  FurryRenderer::Strands strands{.fur_count = kBeaverFurCount, .fur_seed = 91};
  FurryRenderer::Bounds bounds{.center = BeaverModel::kBoundsCenter,
                               .radius = BeaverModel::kBoundsRadius};
  beaver_renderer_ = make_unique<FurryRenderer>(
      fur_shaders_, BeaverModel::Build(), 1, strands, bounds);

  mishka_renderer_ = make_unique<BearRenderer>(
      fur_shaders_, actors.GetMishkaModel(), RestingBear::kStrandCount);
  mishka_renderer_->SetMaxFurLength(fur::kMaxLength * RestingBear::kFurLength);

  strands = {.fur_count = kChonkFurCount, .fur_seed = 133};
  bounds = {.center = RaccoonModel::kBoundsCenter,
            .radius = RaccoonModel::kBoundsRadius};
  chonk_renderer_ = make_unique<FurryRenderer>(
      fur_shaders_, RaccoonModel::Build(Actors::kChonkGirth), 1, strands,
      bounds);
  strands.fur_count = kFanFurCount;
  strands.fur_seed = 177;
  fans_renderer_ =
      make_unique<FurryRenderer>(fur_shaders_, RaccoonModel::Build(),
                                 RaccoonFans::kCount, strands, bounds);
  // (all but Mo)
  helpers_renderer_ = make_unique<FurryRenderer>(
      fur_shaders_, RaccoonModel::Build(),
      actors.GetOpeningCast().GetRaccoons().size() - 1, strands, bounds);
  mo_renderer_ = make_unique<FurryRenderer>(
      fur_shaders_, RaccoonModel::Build(OpeningCast::kMoGirth), 1, strands,
      bounds);

  // The wild animals: a few of every kind, drawn where the bear is
  strands = {.fur_count = kSquirrelFurCount, .fur_seed = 211};
  bounds = {.center = SquirrelModel::kBoundsCenter,
            .radius = SquirrelModel::kBoundsRadius};
  squirrel_renderer_ = make_unique<FurryRenderer>(
      fur_shaders_, SquirrelModel::Build(),
      Wildlife::kSquirrelCount + OpeningCast::kSquirrels, strands, bounds);
  strands = {.fur_count = kBadgerFurCount, .fur_seed = 223};
  bounds = {.center = BadgerModel::kBoundsCenter,
            .radius = BadgerModel::kBoundsRadius};
  badger_renderer_ = make_unique<FurryRenderer>(
      fur_shaders_, BadgerModel::Build(),
      Wildlife::kBadgerCount + OpeningCast::kBadgers, strands, bounds);
  furry_renderers_ = {hedgehog_renderer_.get(), beaver_renderer_.get(),
                      chonk_renderer_.get(),    fans_renderer_.get(),
                      squirrel_renderer_.get(), badger_renderer_.get(),
                      helpers_renderer_.get(),  mo_renderer_.get()};
  for (const FurryRenderer* renderer : furry_renderers_) {
    animal_statistics_.animals += static_cast<int>(renderer->GetCount());
  }
  main_shader_->Enable();  // the renderers compiled their own shaders
}

SceneRenderer::~SceneRenderer() = default;

void SceneRenderer::PlaceSalmon(vec3 center, const quat& rotation, int bites,
                                float wiggle) {
  const float scale = SalmonPools::kScale;
  const vec3 up(0.0f, 1.0f, 0.0f);
  if (bites < 1) {
    // The head swings against the tail, around where it joins the body
    const float swing = -0.35f * wiggle;
    const vec3 offset(0.0f, 0.0f, kSalmonHeadJoint * scale);
    const vec3 joint = center + rotation * offset;
    const quat turn = rotation * angleAxis(swing, up);
    creatures_->Add(CreatureModel::kSalmonHead, joint - turn * offset, turn,
                    scale);
    creatures_->Add(CreatureModel::kSalmonNeck, joint,
                    rotation * angleAxis(0.5f * swing, up), scale);
  }
  const vec3 joint =
      center + rotation * vec3(0.0f, 0.0f, kSalmonTailJoint * scale);
  if (bites < 2) {
    creatures_->Add(CreatureModel::kSalmonBody, center, rotation, scale);
    creatures_->Add(CreatureModel::kSalmonWaist, joint,
                    rotation * angleAxis(0.5f * wiggle, up), scale);
  }
  if (bites < 3) {
    creatures_->Add(CreatureModel::kSalmonTail, joint,
                    rotation * angleAxis(wiggle, up), scale);
  }
}

void SceneRenderer::Place(const QuestDirector& quests) {
  creatures_->Clear();
  const vector<Hedgehog>& hedgehogs = actors_.GetHedgehogs();
  for (std::size_t i = 0; i < hedgehogs.size(); ++i) {
    Hedgehog::Pose pose = hedgehogs[i].GetPose();
    hedgehog_renderer_->SetPose(i, pose.parts, pose.bristle);
  }
  const SalmonPools& salmon = actors_.GetSalmon();
  for (const SalmonPools::Jump& jump : salmon.GetJumps()) {
    PlaceSalmon(jump.Position(), jump.Rotation(), 0, jump.Wiggle());
  }
  BearCharacter::HeldFish held;
  if (actors_.GetBear().GetCharacter().GetHeldFish(held)) {
    PlaceSalmon(held.center, held.rotation, held.bites, held.wiggle);
  }
  for (const SalmonPools::Droplet& droplet : salmon.GetDroplets()) {
    creatures_->Add(CreatureModel::kDroplet, droplet.position,
                    quat(1.0f, 0.0f, 0.0f, 0.0f), droplet.size);
  }
  beaver_renderer_->SetPose(0, actors_.GetBeaver().GetPose());

  // The partners of the quests that have something for the bear: a golden
  // exclamation mark, a blue one if the quest was completed and can be done
  // again
  for (const QuestDirector::MarkerSpot& spot : quests.GetMarkers()) {
    CreatureModel marker = spot.marker == Quest::Marker::kRepeatable
                               ? CreatureModel::kQuestMarkerRepeatable
                               : CreatureModel::kQuestMarker;
    creatures_->Add(marker, spot.partner->GetMarkerPosition(),
                    spot.partner->GetMarkerRotation(),
                    spot.partner->GetMarkerScale());
  }

  // Chonk only moves while the camera is close enough to see it move, a fan
  // in the woods is hidden
  const Raccoon& chonk = actors_.GetChonk();
  if (!chonk_posed_ || distance(camera_.GetPosition(), chonk.GetPosition()) <
                           Actors::kAnimateDistance) {
    chonk_renderer_->SetPose(0, chonk.GetPose());
    chonk_posed_ = true;
  }
  PlaceAnimals(actors_.GetFans().GetRaccoons(), *fans_renderer_);

  // The wild animals around the bear: the squirrels and the badgers like the
  // other animals with fur, the gulls as parts like the salmon
  const Wildlife& wildlife = actors_.GetWildlife();
  PlaceAnimals(wildlife.GetSquirrels(), *squirrel_renderer_);
  PlaceAnimals(wildlife.GetBadgers(), *badger_renderer_);
  // ... and the ones at the whale
  const OpeningCast& opening = actors_.GetOpeningCast();
  PlaceAnimals(opening.GetSquirrels(), *squirrel_renderer_,
               Wildlife::kSquirrelCount);
  PlaceAnimals(opening.GetBadgers(), *badger_renderer_, Wildlife::kBadgerCount);
  const vector<Raccoon>& raccoons = opening.GetRaccoons();
  PlaceAnimal(raccoons[OpeningQuest::kMo], *mo_renderer_, 0);
  for (std::size_t i = 0, slot = 0; i < raccoons.size(); ++i) {
    if (i != static_cast<std::size_t>(OpeningQuest::kMo)) {
      PlaceAnimal(raccoons[i], *helpers_renderer_, slot++);
    }
  }
  const Whale& whale = opening.GetWhale();
  if (whale.IsVisible()) {
    creatures_->AddWhale(whale.GetCenter(), whale.GetRotation(),
                         whale.GetTailBend(), Whale::kScale);
  }
  for (const vector<Badger>* badgers :
       {&wildlife.GetBadgers(), &opening.GetBadgers()}) {
    for (const Badger& badger : *badgers) {
      for (const Badger::Clod& clod : badger.GetClods()) {
        creatures_->Add(CreatureModel::kClod, clod.position,
                        quat(1.0f, 0.0f, 0.0f, 0.0f), clod.size);
      }
    }
  }
  for (const vector<Seagull>* gulls :
       {&wildlife.GetSeagulls(), &opening.GetSeagulls()}) {
    for (const Seagull& seagull : *gulls) {
      for (const Seagull::Part& part : seagull.GetParts()) {
        creatures_->Add(part.model, part.position, part.rotation, part.scale);
      }
    }
  }
  adventure_.Place(*creatures_, camera_.GetPosition());
}

render::CameraView SceneRenderer::GetCameraView() {
  render::CameraView view;
  view.view = camera_.GetViewMatrix();
  view.projection = camera_.GetProjectionMatrix();
  view.position = camera_.GetPosition();
  view.field_of_view = camera_.GetFieldOfView();
  view.aspect_ratio = camera_.GetAspectRatio();
  view.near_plane = camera_.GetNearPlane();
  return view;
}

void SceneRenderer::FillFrameUniforms(render::FrameUniforms& uniforms) {
  world_.FillFrameUniforms(uniforms);
}

void SceneRenderer::PrepareFrame() { world_.PrepareFrame(); }

bool SceneRenderer::BindGroundFog() {
  world_.BindGroundFog();
  return true;
}

void SceneRenderer::UploadBear() {
  UploadSkin(actors_.GetBear().GetCharacter(), *bear_renderer_, bear_uploaded_);
}

void SceneRenderer::UploadMishka() {
  UploadSkin(actors_.GetMishka(), *mishka_renderer_, mishka_uploaded_);
}

bool SceneRenderer::IsBearVisible(const ViewFrustum& frustum) const {
  const BearCharacter& character = actors_.GetBear().GetCharacter();
  return frustum.SphereInFrustum(character.GetBoundsCenter(),
                                 character.GetBoundsRadius()) !=
         ViewFrustum::kOutside;
}

void SceneRenderer::DrawShadowCasters(const render::ShadowCascade& cascade) {
  world_.DrawShadows(cascade, camera_.GetPosition());
  creatures_->DrawShadow(cascade);
  depth_shader_->Enable();
  depth_shader_->Set("lightSpaceMatrix", cascade.light_space);
  // Only the animals whose shadow can be seen in this map
  ViewFrustum frustum = camera_.GetViewFrustum();
  for (FurryRenderer* renderer : furry_renderers_) {
    renderer->DrawShadow(depth_shader_.get(), cascade, frustum,
                         camera_.GetPosition());
  }
  const RestingBear& mishka = actors_.GetMishka();
  if (cascade.Contains(mishka.GetBoundsCenter(), mishka.GetBoundsRadius())) {
    UploadMishka();
    mishka_renderer_->DrawSurface(depth_shader_.get());
  }
  UploadBear();
  bear_renderer_->DrawSurface(depth_shader_.get());
  for (const unique_ptr<Geometry>& geometry : geometries_) {
    const Model& model = geometry->GetModel();
    float scale = std::max({length(vec3(geometry->model_matrix[0])),
                            length(vec3(geometry->model_matrix[1])),
                            length(vec3(geometry->model_matrix[2]))});
    if (cascade.Contains(vec3(geometry->model_matrix *
                              vec4(model.GetBoundingSphereCenter(), 1.0f)),
                         model.GetBoundingSphereRadius() * scale)) {
      geometry->Draw(depth_shader_.get());
    }
  }
}

void SceneRenderer::DrawMain(const render::RenderSettings& settings) {
  normal_mapping_enabled_ = settings.normal_mapping;
  mat4 view = camera_.GetViewMatrix();
  mat4 projection = camera_.GetProjectionMatrix();
  ViewFrustum frustum = camera_.GetViewFrustum();
  vec3 eye = camera_.GetPosition();

  // 1. Opaque: the terrain and the vegetation, the salmon (shaded like the
  // vegetation), the objects of the track and the signs (they glow)
  world_.DrawOpaque(frustum, eye, view_frustum_culling_enabled_);
  creatures_->Draw();
  main_shader_->Enable();
  drawn_geometry_count_ =
      DrawGeometries(main_shader_, view, projection,
                     view_frustum_culling_enabled_ ? &frustum : nullptr, false);
  light_shader_->Enable();
  light_shader_->Set("view", view);
  light_shader_->Set("projection", projection);
  for (const unique_ptr<Geometry>& arrow : arrows_) {
    arrow->Draw(light_shader_.get());
  }

  // 2. The sky behind everything (not in wireframe mode)
  if (!settings.wireframe) {
    world_.DrawSky();
  }

  // 3. The bears and the animals with fur: their fur and spines are blended
  // with what is behind them
  BearRenderContext context;
  context.view = view;
  context.projection = projection;
  context.eye = eye;
  if (!view_frustum_culling_enabled_ || IsBearVisible(frustum)) {
    UploadBear();
    bear_renderer_->DrawShaded(
        context, actors_.GetBear().GetCharacter().GetBoundsCenter());
    ++drawn_geometry_count_;
  }
  animal_statistics_.drawn = animal_statistics_.moved = 0;
  for (FurryRenderer* renderer : furry_renderers_) {
    renderer->DrawShaded(context, frustum);
    animal_statistics_.drawn += renderer->GetDrawnCount();
    // also for the shadow maps of this frame
    animal_statistics_.moved += renderer->TakeMovedCount();
  }
  const RestingBear& mishka = actors_.GetMishka();
  if (!view_frustum_culling_enabled_ ||
      frustum.SphereInFrustum(mishka.GetBoundsCenter(),
                              mishka.GetBoundsRadius()) !=
          ViewFrustum::kOutside) {
    UploadMishka();
    mishka_renderer_->DrawShaded(context, mishka.GetBoundsCenter());
  }

  // 4. Transparent: the water, the falling snow, the effects
  world_.DrawTransparent(settings.transparency, eye);
  effects_renderer_->Draw(adventure_.GetEffects().GetParticles());
  glActiveTexture(GL_TEXTURE0);
}

void SceneRenderer::RenderFromCamera(Shader* shader) {
  ViewFrustum frustum = camera_.GetViewFrustum();
  shader->Enable();
  drawn_geometry_count_ = DrawGeometries(
      shader, camera_.GetViewMatrix(), camera_.GetProjectionMatrix(),
      view_frustum_culling_enabled_ ? &frustum : nullptr, true);
}

int SceneRenderer::DrawGeometries(Shader* shader, const mat4& view,
                                  const mat4& projection,
                                  const ViewFrustum* frustum, bool with_bear) {
  shader->Set("view", view);
  shader->Set("projection", projection);

  int drawn_geometries = 0;
  if (with_bear && (!frustum || IsBearVisible(*frustum))) {
    UploadBear();
    bear_renderer_->DrawSurface(shader);
    ++drawn_geometries;
  }
  for (const unique_ptr<Geometry>& geometry : geometries_) {
    if (frustum && !geometry->IsVisible(*frustum)) {
      continue;
    }
    shader->Set("normalMappingEnabled",
                normal_mapping_enabled_ && geometry->GetHasNormalMap());
    geometry->Draw(shader);
    ++drawn_geometries;
  }

  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D, 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, 0);
  return drawn_geometries;
}

}  // namespace bibo::scene
