#include "Scene.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <span>

#include "../Util/Console.hpp"
#include "../Util/Math.hpp"
#include "../World/MaterialTextures.hpp"
#include "../World/TrackTerrain.hpp"
#include "RestSpot.hpp"

namespace bibo::scene {

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;
using math::kUp;
using resources::Mesh;
using std::cout;
using std::endl;
using std::make_unique;
using std::numeric_limits;
using std::string;
using std::unique_ptr;
using std::vector;

namespace {
const char* const kTrackFile = "Model/SnowTerrain/track1.dae";
// How long the loading may wait for the world around the start (it goes on
// streaming afterwards)
const float kWorldLoadingTimeout = 30.0f;
const int kHedgehogCount = 12;
// The arrows on the signs of the track: a node of the track file, an arrow that
// points along its -x axis, its z axis is up. This high above the foot of the
// stone, this much smaller than in the file, this far in front of the middle of
// the stone.
const char* const kArrowNode = "Pfeil0";
const float kArrowHeight = 2.2f, kArrowScale = 0.7f, kArrowDistance = 0.62f;
// The race goes along -z at the start (the bear looks there, Bear::Bear)
const vec3 kStartDirection(0.0f, 0.0f, -1.0f);
// The bear starts behind the starting line (a bit to its left), the beaver
// sits next to the line at the left side of the track
const float kSpawnBehindLine = 7.0f, kSpawnSide = -0.8f;
const float kBeaverSide = -5.0f, kBeaverBehindLine = 1.5f;
// In a conversation the bear keeps this distance to the animal (center to
// center, so that their faces do not touch). It talks to Chonk from a bit
// closer (it is smaller), it inspects the flat stone from closer still.
const float kTalkSpacing = 3.6f, kChonkSpacing = 3.2f, kStoneSpacing = 2.4f;
// On the opening quest the bear stays in front of the nose of the whale while
// it pushes: this close to it, how quickly it goes to the middle
const float kPushReach = 1.6f, kPushCenter = 0.9f;
// The bear pushes when the player moves it within this angle towards the sea
// (cosine)
const float kPushAngle = 0.35f;
// Behind the main menu the camera swings this slowly (radians per second, see
// RestSpot.hpp), the bear is this far beside the middle of the picture
const float kMenuRate = 0.16f;
const float kMenuAside = 0.3f;
// Shots into the distance look at a point this far away: the camera keeps clear
// of everything between it and that point
const float kLookAhead = 4.0f;
// On its way from the lookout to the bay the camera flies in an arc this high
const float kFlightHeight = 6.0f;
// A place to rest: the bear stands this close to the ground of the height field
// (not on a rock), this high above the sea
const float kRestHeight = 0.5f, kRestAboveSea = 0.5f;
// ... and this far inland from the middle of the bay after the opening quest
const float kRestInland = 6.0f;
// The race is lost when the bear is this deep in the water (its paws)
const float kInWaterDepth = 0.35f;

// The vertices of the meshes of a geometry in world space
vector<vec3> WorldVertices(Geometry* geometry) {
  vector<vec3> points;
  for (const Mesh& mesh : geometry->GetModel().meshes) {
    for (const vec3& vertex : mesh.vertices) {
      points.push_back(vec3(geometry->model_matrix * vec4(vertex, 1.0f)));
    }
  }
  return points;
}
}  // namespace

Geometry* Scene::AddGeometry(const aiScene* track, const char* node_name,
                             Texture* texture, Texture* normal_map) {
  geometries_.push_back(make_unique<Geometry>(mat4(1.0f), main_shader_, track,
                                              node_name, texture, normal_map));
  return geometries_.back().get();
}

Scene::Scene(GLFWwindow* window, Shader* shader,
             physics::PhysicsWorld* physics_world, const Start& start)
    : main_shader_(shader),
      physics_world_(physics_world),
      start_(start),
      rest_place_(start) {
  shader->Enable();

  // All geometries are nodes of the same scene file, which is only loaded once
  // (it is ~20 MB of XML)
  util::ScenePtr track = util::LoadSceneFromFile(kTrackFile);
  if (!track) {
    util::FatalError(string("Could not load ") + kTrackFile);
  }
  const aiScene* track_scene = track.get();

  camera_ = make_unique<Camera>(vec3(0.0f, 1.0f, 2.0f), vec3(0.0f, 0.0f, -1.0f),
                                vec3(0.0f, 1.0f, 0.0f), *window);

  // chequered flag (generated, no image file)
  textures_.push_back(Texture::CreateCheckerboard(256, 8, 0));
  Texture* checkerboard = textures_.back().get();
  textures_.push_back(make_unique<Texture>("Texture/wood16.jpg", 0));
  Texture* wood = textures_.back().get();

  // The bear (Actors) is knocked down when it runs into a hedgehog
  auto bear =
      make_unique<Bear>(track_scene, physics_world,
                        [this](const physics::CharacterController::Hit& hit) {
                          actors_->OnBearHit(hit);
                        });

  finish_line_ = AddGeometry(track_scene, "FinishLine", checkerboard);
  // A ring of stone in the forest
  Geometry* torus = AddGeometry(track_scene, "Torus", wood);
  torus->material_layer = world::kMaterialRock;
  torus->material_scale = 1.5f;
  InitPhysicsBodies();
  InitFinishLine(finish_line_);

  // The camera stays out of the terrain and the trees
  camera_->SetCollisionProbe([this](vec3 from, vec3 to, float radius) {
    physics::RayHit hit;
    return this->physics_world_->CastSphere(from, to - from, radius, hit, true)
               ? hit.fraction
               : 1.0f;
  });

  InitWorld(*track_scene, *bear);
  InitSigns(*track_scene, checkerboard);
  Actors::Homes homes = InitStart(*bear);
  homes.hedgehogs =
      world_->GetGenerator().GetLayout().ChooseHomes(kHedgehogCount);
  actors_ = make_unique<Actors>(std::move(bear), homes, *world_,
                                *physics_world_, *camera_);
  InitQuests();
  adventure_ = make_unique<Adventure>(*world_, *physics_world_);
  renderer_ =
      make_unique<SceneRenderer>(main_shader_, *camera_, *world_, *actors_,
                                 *adventure_, geometries_, arrows_);
  BeginStory();
  camera_->SnapBehind(CameraTarget());
  world_->FinishLoading(camera_->GetPosition(), GetBear().GetPosition(),
                        kWorldLoadingTimeout);
  renderer_->Place(*quests_);
}

Scene::~Scene() = default;

void Scene::InitWorld(const aiScene& track, const Bear& bear) {
  cout << "Generating the island..." << endl;
  // The world must not cover the objects of the track
  vector<world::KeepClear> keep_clear;
  auto keep = [&](Geometry* geometry) {
    // Sphere around the vertices in world space (the model matrices of some
    // objects scale the axes differently)
    vector<vec3> points = WorldVertices(geometry);
    vec3 low(numeric_limits<float>::max()),
        high(numeric_limits<float>::lowest());
    for (const vec3& point : points) {
      low = glm::min(low, point);
      high = glm::max(high, point);
    }
    world::KeepClear object{0.5f * (low + high), 0.0f};
    for (const vec3& point : points) {
      object.radius = std::max(object.radius, distance(object.center, point));
    }
    if (!points.empty()) {
      keep_clear.push_back(object);
    }
  };
  // the finish line and the stone ring
  for (const unique_ptr<Geometry>& geometry : geometries_) {
    keep(geometry.get());
  }
  vector<glm::vec2> checkpoints(std::begin(rules::kCheckpoints),
                                std::end(rules::kCheckpoints));
  vec3 start = bear.GetPosition();
  world_ = make_unique<world::World>(track, glm::vec2(start.x, start.z),
                                     glm::vec2(0.0f, -1.0f), checkpoints,
                                     keep_clear, physics_world_);
}

void Scene::InitSigns(const aiScene& track, Texture* texture) {
  // The stones of the signs belong to the world, the arrows on them glow
  for (const world::TrackLayout::Sign& sign :
       world_->GetGenerator().GetLayout().GetSigns()) {
    arrows_.push_back(make_unique<Geometry>(mat4(1.0f), main_shader_, &track,
                                            kArrowNode, texture));
    Geometry& arrow = *arrows_.back();
    const vec3 front(sign.facing.x, 0.0f, sign.facing.y);
    // The runners look against the front, their left is on this side
    const vec3 left = cross(front, kUp);
    const vec3 tip = sign.left ? left : -left;
    const mat4 turn(vec4(-tip, 0.0f), vec4(front, 0.0f), vec4(kUp, 0.0f),
                    vec4(0.0f, 0.0f, 0.0f, 1.0f));
    const vec3 middle = GroundAt(vec3(sign.position.x, 0.0f, sign.position.y)) +
                        kArrowHeight * kUp + kArrowDistance * front;
    arrow.model_matrix =
        glm::translate(mat4(1.0f), middle) * turn *
        glm::scale(mat4(1.0f), vec3(kArrowScale)) *
        glm::translate(mat4(1.0f), -arrow.GetModel().GetBoundingSphereCenter());
  }
}

Actors::Homes Scene::InitStart(Bear& bear) {
  Actors::Homes homes;
  const vec3 behind = -kStartDirection;
  // The beaver sits at the side of the track next to the starting line and
  // looks across it, towards the bear coming from the start
  homes.beaver = GroundAt(finish_line_trigger_.center +
                          finish_line_trigger_.across * kBeaverSide +
                          behind * kBeaverBehindLine);
  homes.beaver_direction = normalize(finish_line_trigger_.across *
                                         (kBeaverSide > 0.0f ? -1.0f : 1.0f) +
                                     0.6f * behind);

  track_start_ = bear.GetPosition();
  // In deep water the bear swims
  bear.GetCharacter().SetWaterLevel(world_->GetGenerator().GetSeaLevel());
  SetBearStart(bear);
  bear.Reset();
  return homes;
}

void Scene::SetBearStart(Bear& bear) {
  // Behind the starting line: the beaver and the line are in front of it
  const world::WorldGenerator& generator = world_->GetGenerator();
  vec3 spawn = track_start_ - kStartDirection * kSpawnBehindLine +
               finish_line_trigger_.across * kSpawnSide;
  vec3 direction = kStartDirection;
  const bool under_water =
      start_.kind == Start::Kind::kPlace &&
      generator.Height(start_.position) < generator.GetSeaLevel();
  if (start_.kind == Start::Kind::kOpening || under_water) {
    const world::PointOfInterest* den =
        generator.GetLandmarks().Find(world::PointOfInterest::Kind::kDen);
    spawn = den->position;
    direction = vec3(den->facing.x, 0.0f, den->facing.y);
  } else if (start_.kind == Start::Kind::kPlace) {
    // Around the place where it was: where the camera sees it
    const rest::Spot spot =
        rest::Find({start_.position, start_.direction},
                   rest::FindObstacles(generator, start_.position),
                   [&generator](vec2 position, float& height) {
                     height = std::max(generator.Height(position),
                                       generator.GetSeaLevel());
                     return height > generator.GetSeaLevel() + kRestAboveSea &&
                            generator.CaveRoofTop(position) < -1000.0f;
                   });
    spawn = vec3(spot.position.x, 0.0f, spot.position.y);
    direction = vec3(spot.direction.x, 0.0f, spot.direction.y);
  }
  bear.GetCharacter().SetStart(
      GroundAt(spawn) + kUp * (BearCharacter::GroundOffset() + 0.05f),
      direction);
}

void Scene::BeginStory() {
  const bool opening = start_.kind == Start::Kind::kOpening;
  swing_time_ = 0.0f;
  if (opening) {
    opening_quest_->Begin();
  } else if (start_.kind == Start::Kind::kPlace) {
    opening_quest_->SetCompleted();
    day_cycle_.SetHour(start_.hour);
    lies_down_ = true;
  }
  last_opening_stage_ = opening_quest_->GetStage();
  actors_->ResetOpening(opening);
}

void Scene::SetPlaying(bool playing) {
  if (playing_ && !playing) {
    lies_down_ = start_.kind == Start::Kind::kPlace;
    swing_time_ = 0.0f;
  }
  playing_ = time_passing_ = playing;
  adventure_->SetPlaying(playing);
}

void Scene::InitQuests() {
  quests_ = make_unique<QuestDirector>([this](vec3 position, float distance) {
    return CanTalkAt(position, distance);
  });
  Actors& actors = *actors_;
  // How the game begins
  OpeningCast& cast = actors.GetOpeningCast();
  opening_quest_ = &quests_->Add(
      make_unique<OpeningQuest>(),
      {{&cast.GetPip()}, {&cast.GetMo()}, {&cast.GetWhale()}},
      [this](OpeningQuest::Situation& situation, const vector<bool>&) {
        situation.playing = playing_;
        actors_->GetOpeningCast().Describe(situation);
      });
  // The race around the track: Bober, the beaver at the start, offers it
  race_quest_ = &quests_->Add(
      make_unique<RaceQuest>(finish_line_trigger_, kStartDirection),
      {{&actors.GetBeaver(), RaceQuest::kTalkDistance, kTalkSpacing}},
      [this](RaceQuest::Situation& situation, const vector<bool>& near) {
        situation.bear = GetBear().GetPosition();
        situation.near_beaver = near[0];
        situation.swimming = IsBearInWater();
        situation.on_track = RaceQuest::IsOnTrack(
            world_->GetGenerator().GetPath(), situation.bear);
        situation.at_start = at_start_;
      });
  // Fishing in all pools for Mishka, who lies at the largest one
  salmon_quest_ = &quests_->Add(
      make_unique<SalmonQuest>(
          static_cast<int>(actors.GetSalmon().GetPools().size())),
      {{&actors.GetMishka(), SalmonQuest::kTalkDistance, kTalkSpacing}},
      [this](SalmonQuest::Situation& situation, const vector<bool>& near) {
        situation.near_mishka = near[0];
        situation.eaten_pool = actors_->TakeEatenPool();
        ate_salmon_ = situation.eaten_pool >= 0;
      });
  // The standing stones for Chonk, the raccoon at the trailhead of the paths
  stones_quest_ = &quests_->Add(
      make_unique<StonesQuest>(),
      {{&actors.GetChonk(), StonesQuest::kTalkDistance, kChonkSpacing},
       {&actors.GetStoneCircle(), StonesQuest::kInspectDistance,
        kStoneSpacing}},
      [this](StonesQuest::Situation& situation, const vector<bool>& near) {
        situation.near_chonk = near[StonesQuest::kChonk];
        situation.near_stone = near[StonesQuest::kFlatStone];
        situation.at_stones =
            actors_->GetStoneCircle().Contains(GetBear().GetPosition());
      });
}

const TalkPartner* Scene::GetTalkPartner() const {
  const QuestDirector::Partner* partner = quests_->GetTalkPartner();
  return partner ? partner->who : nullptr;
}

vec3 Scene::GroundAt(vec3 position) const {
  return vec3(position.x,
              world_->GetGenerator().Height(vec2(position.x, position.z)),
              position.z);
}

bool Scene::IsBearInWater() const {
  return GetBear().GetCharacter().GetWaterDepth() > kInWaterDepth;
}

bool Scene::CanTalkAt(vec3 position, float distance) const {
  // It can talk when it stands (not while it tumbles, swims or eats)
  const BearCharacter& character = GetBear().GetCharacter();
  vec3 offset = position - GetBear().GetPosition();
  return length(vec2(offset.x, offset.z)) < distance &&
         character.GetState() == BearCharacter::State::kControl &&
         !character.IsSwimming() &&
         character.GetFish() == BearCharacter::Fish::kNone;
}

bool Scene::TurnTowards(vec3 direction, BearInput& input) const {
  vec3 facing = GetBear().GetDirection();
  direction.y = 0.0f;
  if (length(direction) < 1e-4f) {
    return true;
  }
  direction = normalize(direction);
  // Positive: the direction is to the left
  float angle = std::atan2(cross(facing, direction).y, dot(facing, direction));
  if (std::abs(angle) < 0.08f) {
    return true;
  }
  input.turn =
      std::copysign(std::clamp(std::abs(angle) * 2.0f, 0.35f, 1.0f), angle);
  return false;
}

BearInput Scene::MakeOpeningInput() const {
  using Stage = OpeningQuest::Stage;
  BearInput input;
  const OpeningCast& cast = actors_->GetOpeningCast();
  const vec3 bear = GetBear().GetPosition();
  switch (opening_quest_->GetStage()) {
    case Stage::kSunrise: {
      // To the middle of the lookout, then it looks at the sun
      const vec2 middle = cast.GetStage().lookout;
      vec3 way(middle.x - bear.x, 0.0f, middle.y - bear.z);
      if (length(way) > 1.0f && opening_quest_->GetStageTime() < 4.0f) {
        input.move = 0.3f * normalize(way);
      } else {
        TurnTowards(world::DayCycle::SunAt(OpeningQuest::kSunUpHour), input);
      }
      break;
    }
    case Stage::kMeeting:
    case Stage::kFarewell: {
      const vector<Raccoon>& raccoons = cast.GetRaccoons();
      TurnTowards(
          0.5f * (raccoons[0].GetPosition() + raccoons[1].GetPosition()) - bear,
          input);
      break;
    }
    case Stage::kRescued:
      TurnTowards(cast.GetWhale().GetCenter() - bear, input);
      break;
    default:
      break;
  }
  return input;
}

vec3 Scene::GuideToWhale(vec3 move) const {
  const Whale& whale = actors_->GetOpeningCast().GetWhale();
  const vec3 bear = GetBear().GetPosition();
  const vec3 to_sea(whale.GetToSea().x, 0.0f, whale.GetToSea().y);
  if (opening_quest_->GetStage() != OpeningQuest::Stage::kPushing ||
      dot(move, to_sea) < kPushAngle || !whale.IsAtNose(bear, kPushReach)) {
    return move;
  }
  // The nose is round, without help the bear would slip off to the side
  vec3 aside = whale.GetNose() - bear;
  aside.y = 0.0f;
  aside -= to_sea * dot(aside, to_sea);
  const vec3 pushing = to_sea + kPushCenter * aside;
  return length(move) * normalize(pushing);
}

BearInput Scene::MakeBearInput(const input::PlayerInput& player) {
  BearInput input;
  RaceQuest::Stage stage = race_quest_->GetStage();
  if (stage != RaceQuest::Stage::kWalkingToStart) {
    at_start_ = false;
  }
  if (quests_->IsPlayerInControl()) {
    input.move = GuideToWhale(input::CameraRelative(
        player.move, camera_->GetForward(), camera_->GetRight()));
    // The button that answered the beaver must be released before the bear
    // jumps
    jump_blocked_ = jump_blocked_ && player.jump;
    input.jump = player.jump && !jump_blocked_;
    return input;
  }
  jump_blocked_ = true;
  if (opening_quest_->IsActive()) {
    return MakeOpeningInput();
  }
  const QuestDirector::Partner* partner = quests_->GetTalkPartner();
  if (partner != nullptr && !(stage == RaceQuest::Stage::kWalkingToStart ||
                              stage == RaceQuest::Stage::kCountdown)) {
    // It turns to the animal it talks to (or the flat stone), steps back a
    // little if it came too close and walks up to it if it is too far away, so
    // that they talk face to face
    vec3 to_partner = partner->who->GetPosition() - GetBear().GetPosition();
    float away = length(vec2(to_partner.x, to_partner.z));
    bool facing = TurnTowards(to_partner, input);
    if (facing && away < partner->spacing - 0.2f) {
      input.forward = -0.35f;
    } else if (facing && away > partner->spacing + 0.6f) {
      input.forward =
          std::clamp(0.3f * (away - partner->spacing), 0.15f, 0.35f);
    }
  } else if (stage == RaceQuest::Stage::kWalkingToStart) {
    // Walks up to the starting line and turns along the track
    vec3 to_start = race_quest_->GetStartPosition() - GetBear().GetPosition();
    to_start.y = 0.0f;
    float distance = length(to_start);
    if (distance > 0.35f) {
      input.move =
          to_start / distance *
          glm::mix(0.15f, 0.35f, std::clamp(distance / 2.0f, 0.0f, 1.0f));
    } else {
      at_start_ = TurnTowards(race_quest_->GetStartDirection(), input);
    }
  }
  return input;  // the countdown: it stands still
}

void Scene::PlaceAtStart() {
  vec3 start = race_quest_->GetStartPosition();
  vec3 here = GetBear().GetPosition();
  if (!at_start_ || length(vec2(start.x - here.x, start.z - here.z)) > 1.0f) {
    world_->EnsureCollision(start, camera_->GetPosition());
    GetBear().GetCharacter().PlaceAt(
        GroundAt(start) + kUp * (BearCharacter::GroundOffset() + 0.05f),
        race_quest_->GetStartDirection());
  }
  camera_->SnapBehind(CameraTarget());
}

void Scene::ShowResting(vec3 direction, float away, float time_delta) {
  const bool cut = swing_time_ <= 0.0f;
  swing_time_ += time_delta;
  const vec2 flat = rest::ToCamera(
      vec2(direction.x, direction.z),
      rest::kViewAngle + rest::kViewSwing * std::sin(kMenuRate * swing_time_));
  const vec3 to_eye(flat.x, 0.0f, flat.y);
  const vec3 bear = GetBear().GetPosition();
  const vec3 aside = cross(kUp, to_eye) * (kMenuAside * away);
  camera_->Shot(bear + to_eye * away + kUp * 0.55f, bear - aside - kUp * 0.15f,
                time_delta, cut);
}

bool Scene::ShowOpening(float time_delta) {
  using Stage = OpeningQuest::Stage;
  const Stage stage = opening_quest_->GetStage();
  const bool cut = stage != last_opening_stage_;
  const float time = opening_quest_->GetStageTime();
  const OpeningCast& cast = actors_->GetOpeningCast();
  const vec3 bear = GetBear().GetPosition();
  const vector<Raccoon>& raccoons = cast.GetRaccoons();
  const vec3 guides =
      0.5f * (raccoons[0].GetPosition() + raccoons[1].GetPosition());
  auto flat = [](vec2 v) { return vec3(v.x, 0.0f, v.y); };
  vec3 eye, target;
  switch (stage) {
    case Stage::kSleeping:
      ShowResting(flat(cast.GetStage().den_facing), 4.6f, time_delta);
      last_opening_stage_ = stage;
      return true;
    case Stage::kWaking: {
      // The raccoons come from the right, the bear lies at the left side
      const vec3 facing = flat(cast.GetStage().den_facing);
      const vec3 right = cross(facing, kUp);
      if (opening_quest_->IsBearAsleep()) {
        target = bear + facing * 1.6f - kUp * 0.1f;
        eye = target + right * 4.6f + facing * 1.4f + kUp * 0.7f;
      } else {
        // Over the shoulder of the bear, they talk to it
        target = bear + facing * 2.4f + kUp * 0.05f;
        eye = bear - facing * 1.9f + right * 2.3f + kUp * 0.75f;
      }
      break;
    }
    case Stage::kSunrise: {
      vec3 to_sun = world::DayCycle::SunAt(OpeningQuest::kSunUpHour);
      to_sun = normalize(vec3(to_sun.x, 0.0f, to_sun.z));
      const vec3 right = cross(to_sun, kUp);
      if (time < OpeningQuest::kLookAtBayTime) {
        // Behind the three of them, slowly closer
        eye = bear - to_sun * (6.5f - 0.25f * time) - right * 1.6f + kUp * 1.5f;
        target = eye + to_sun * kLookAhead + kUp * 0.1f;
      } else {
        // It flies towards the whale and the animals around it
        const vec3 whale = cast.GetWhale().GetCenter();
        const vec3 to_whale = normalize(whale - bear);
        const float way =
            0.9f * glm::smoothstep(OpeningQuest::kLookAtBayTime - 1.0f,
                                   OpeningQuest::kSunriseTime - 1.5f, time);
        eye = glm::mix(bear - to_whale * 2.0f + kUp * 2.4f, whale + kUp * 6.0f,
                       way) +
              kUp * (kFlightHeight * std::sin(math::kPi * way));
        target = eye + normalize(whale - eye) * kLookAhead;
      }
      break;
    }
    case Stage::kMeeting: {
      const vec3 whale = cast.GetWhale().GetNose();
      vec3 ahead = whale - bear;
      ahead.y = 0.0f;
      ahead = length(ahead) > 1e-3f ? normalize(ahead) : kStartDirection;
      eye = bear - ahead * 4.0f + cross(ahead, kUp) * 3.2f + kUp * 1.7f;
      target = glm::mix(guides, whale, 0.35f) + kUp * 0.7f;
      break;
    }
    case Stage::kRescued: {
      const vec3 to_sea = flat(cast.GetStage().to_sea);
      eye = bear - to_sea * 6.5f + cross(to_sea, kUp) * 2.4f + kUp * 2.6f;
      target = glm::mix(bear, cast.GetWhale().GetCenter(), 0.7f) + kUp * 0.5f;
      target = eye + normalize(target - eye) * kLookAhead;
      break;
    }
    case Stage::kFarewell: {
      const vec3 to_sea = flat(cast.GetStage().to_sea);
      target = 0.5f * (bear + guides) + kUp * 0.2f;
      eye = bear + cross(to_sea, kUp) * 3.4f - to_sea * 4.4f + kUp * 1.0f;
      break;
    }
    case Stage::kFollowing:
    case Stage::kDescending:
      if (cut) {
        // The player sees at once where the trail goes
        Camera::FollowTarget behind = CameraTarget();
        const vec3 ahead = flat(cast.PointAhead(9.0f)) - bear;
        behind.direction = normalize(vec3(ahead.x, 0.0f, ahead.z));
        camera_->SnapBehind(behind);
      }
      last_opening_stage_ = stage;
      return false;
    default:
      last_opening_stage_ = stage;
      return false;
  }
  last_opening_stage_ = stage;
  camera_->Shot(eye, target, time_delta,
                cut && stage != Stage::kWaking && stage != Stage::kRescued);
  return true;
}

void Scene::UpdateRest() {
  BearCharacter& bear = GetBear().GetCharacter();
  const int idle = bear.GetRig().GetIdle();
  const bool can_lie = bear.GetState() == BearCharacter::State::kControl &&
                       !bear.IsAirborne() && !bear.IsSwimming();
  if (opening_quest_->IsBearAsleep()) {
    if (can_lie && idle != BearRig::kIdleSleep) {
      bear.StartIdle(BearRig::kIdleSleep);
    }
  } else if (idle == BearRig::kIdleSleep) {
    bear.StartIdle(BearRig::kIdleYawn);  // good morning
  } else if (lies_down_ && can_lie) {
    lies_down_ = false;
    bear.StartIdle(BearRig::kIdleLie);
  }
}

void Scene::UpdateRestPlace() {
  if (opening_quest_->HasCompleted() &&
      rest_place_.kind == Start::Kind::kOpening) {
    // The bear still stands in the sea where the whale was: on the beach
    const OpeningCast::Stage& stage = actors_->GetOpeningCast().GetStage();
    rest_place_.kind = Start::Kind::kPlace;
    rest_place_.position = stage.bay - stage.to_sea * kRestInland;
    rest_place_.direction = -stage.to_sea;
    rest_place_.hour = day_cycle_.GetHour();
  }
  const BearCharacter& bear = GetBear().GetCharacter();
  const vec3 paws = bear.GetPosition() - kUp * BearCharacter::GroundOffset();
  const world::WorldGenerator& generator = world_->GetGenerator();
  const vec2 at(paws.x, paws.z);
  if (!playing_ || !quests_->IsPlayerInControl() ||
      opening_quest_->IsActive() || race_quest_->IsActive() ||
      bear.GetState() != BearCharacter::State::kControl || bear.IsAirborne() ||
      paws.y < generator.GetSeaLevel() + kRestAboveSea ||
      std::abs(paws.y - generator.Height(at)) > kRestHeight ||
      generator.CaveRoofTop(at) > -1000.0f) {
    return;
  }
  rest_place_.kind = Start::Kind::kPlace;
  rest_place_.position = at;
  rest_place_.direction = vec2(bear.GetDirection().x, bear.GetDirection().z);
  rest_place_.hour = day_cycle_.GetHour();
}

void Scene::UpdateWhaleEffects() {
  Whale& whale = actors_->GetOpeningCast().GetWhale();
  if (whale.TakeBlow() && playing_ &&
      whale.GetActivity() == Whale::Activity::kSwimming) {
    events_.Push(Happening{Happening::Type::kWhale});
  }
  if (const float blow = whale.GetBlow(); blow > 0.0f) {
    adventure_->GetEffects().Blow(whale.GetBlowHole(), blow);
  }
  if (whale.IsVisible() && whale.IsMoving()) {
    // The water splashes around its body
    const vec3 middle = whale.GetCenter();
    world_->DisturbWater(vec2(middle.x, middle.z), 1.8f, 0.02f);
  }
}

void Scene::UpdateCamera(float time_delta) {
  RaceQuest::Stage stage = race_quest_->GetStage();
  const QuestDirector::Partner* partner = quests_->GetTalkPartner();
  if (camera_->IsLocked() && ShowOpening(time_delta)) {
    // the shots of the opening quest
  } else if (camera_->IsLocked() && !playing_ &&
             start_.kind == Start::Kind::kPlace) {
    ShowResting(GetBear().GetDirection(), rest::kViewDistance, time_delta);
  } else if (camera_->IsLocked() && quests_->IsInConversation() && partner) {
    // Both from the side, a bit behind the bear (the animal it talks to faces
    // the camera), from the side with more room
    vec3 bear_head = GetBear().GetPosition() + kUp * 0.4f;
    vec3 partner_head = partner->who->GetHeadPosition();
    vec3 across = partner_head - bear_head;
    across.y = 0.0f;
    across = length(across) > 1e-3f ? normalize(across) : kStartDirection;
    vec3 middle = 0.5f * (bear_head + partner_head);
    vec3 best = middle;
    float best_room = -1.0f;
    for (float side : {1.0f, -1.0f}) {
      vec3 eye = middle + cross(across, kUp) * (6.5f * side) - across * 2.0f +
                 kUp * 1.4f;
      physics::RayHit hit;
      float room =
          physics_world_->CastSphere(middle, eye - middle,
                                     Camera::kCollisionRadius, hit, true)
              ? hit.fraction
              : 1.0f;
      if (room > best_room + 0.05f) {
        best = eye;
        best_room = room;
      }
    }
    camera_->Shot(best, middle + kUp * 0.1f, time_delta);
  } else if (camera_->IsLocked() &&
             stage == RaceQuest::Stage::kWalkingToStart) {
    // From beyond the starting line: the bear walks up to it, the beaver cheers
    // next to it
    vec3 start = GroundAt(race_quest_->GetStartPosition());
    vec3 forward = race_quest_->GetStartDirection();
    vec3 right = cross(forward, kUp);
    camera_->Shot(start + forward * 6.5f - right * 1.5f + kUp * 2.4f,
                  GetBear().GetPosition() + kUp * 0.2f, time_delta);
  } else if (camera_->IsLocked()) {
    camera_->Follow(CameraTarget(), time_delta);
  }
  camera_->Update(time_delta);
}

void Scene::Update(float time_delta, const input::PlayerInput& player) {
  physics_world_->Update(time_delta);
  // The camera turns first, the bear moves relative to where the camera looks
  // then (not in a conversation or a cutscene)
  if (quests_->IsPlayerInControl() || !camera_->IsLocked()) {
    camera_->Rotate(player.look.x, player.look.y);
    camera_->Zoom(player.zoom);
    if (player.recenter) {
      camera_->Recenter();
    }
  }

  // The quests: the conversations, the cutscene and the countdown of the race,
  // the race, fishing and the standing stones
  Bear& bear = GetBear();
  const std::size_t first_event = events_.GetAll().size();
  QuestDirector::News news =
      quests_->Update(time_delta, bear.GetPosition(), player, events_);
  RaceQuest::Stage stage = race_quest_->GetStage();
  if (stage != last_stage_ && stage == RaceQuest::Stage::kCountdown) {
    PlaceAtStart();
  }
  last_stage_ = stage;

  // The bear looks at the one it talks to (and the one it would talk to), the
  // animals look at the bear when it is close
  const TalkPartner* partner = GetTalkPartner();
  if (opening_quest_->GetStage() == OpeningQuest::Stage::kWaking &&
      bear.GetCharacter().GetRig().IsIdling()) {
    partner = nullptr;  // it yawns first
  }
  if (partner) {
    bear.GetCharacter().LookAt(partner->GetFacePosition());
  } else {
    bear.GetCharacter().StopLooking();
  }
  UpdateRest();
  const BearInput input = MakeBearInput(player);
  bear.SetInput(input);
  bear.GetCharacter().SetAbilities(adventure_->GetAbilities());

  // The bear and the animals: no salmon jump during the race (no time for a
  // snack), on the salmon quest not out of the pools that are done
  Actors::Situation situation;
  situation.racing = race_quest_->IsActive();
  situation.cheered_on = quests_->IsCheeredOn();
  situation.celebrate = news.celebrate;
  situation.completed = news.completed;
  std::size_t pools = actors_->GetSalmon().GetPools().size();
  situation.closed_pools = situation.racing ? vector<bool>(pools, true)
                           : salmon_quest_->IsActive()
                               ? salmon_quest_->GetDonePools()
                               : vector<bool>();
  const QuestDirector::Partner* talking = quests_->GetConversationPartner();
  situation.talking_to = talking ? talking->who : nullptr;
  situation.opening = opening_quest_;
  situation.bear_heading = input.move;
  actors_->Update(time_delta, situation, events_);
  for (const unique_ptr<Geometry>& geometry : geometries_) {
    geometry->Update();
  }
  UpdateCamera(time_delta);
  UpdateWhaleEffects();
  UpdateAdventure(time_delta, first_event);
  UpdateRestPlace();

  if (opening_quest_->IsActive()) {
    // The time goes with the story, from there on by itself
    day_cycle_.SetHour(opening_quest_->GetHour());
    world_->SetAtmosphere(world::DayCycle::AtmosphereAt(
        opening_quest_->GetHour(), opening_quest_->GetMist()));
  } else {
    if (time_passing_) {
      day_cycle_.Update(time_delta);
    }
    world_->SetAtmosphere(world::DayCycle::AtmosphereAt(day_cycle_.GetHour()));
  }

  // The world streams around the camera, the physics around the bear. The bear
  // and the animals push the plants aside and make ripples on the water.
  for (const Actors::WaterDisturbance& disturbance :
       actors_->TakeWaterDisturbances()) {
    world_->DisturbWater(disturbance.position, disturbance.radius,
                         disturbance.amount);
  }
  world_->Update(time_delta, camera_->GetPosition(), bear.GetPosition(),
                 actors_->GetFoliageBodies());
  renderer_->Place(*quests_);
}

void Scene::UpdateAdventure(float time_delta, std::size_t first_event) {
  Adventure::Situation situation;
  situation.in_control = quests_->IsPlayerInControl();
  situation.on_quest = race_quest_->IsActive() || salmon_quest_->IsActive() ||
                       stones_quest_->IsActive();
  situation.on_quest = situation.on_quest || opening_quest_->IsActive();
  situation.opening = opening_quest_->IsActive();
  situation.racing = race_quest_->IsActive();
  situation.ate_salmon = ate_salmon_;
  situation.race_time = race_quest_->GetRaceTime();
  situation.checkpoint = race_quest_->GetCheckpointsPassed();
  situation.checkpoint_count = race_quest_->GetCheckpointCount();
  if (const TalkPartner* partner = GetTalkPartner()) {
    situation.partner = partner->GetMarkerPosition();
  }
  situation.camera = camera_->GetPosition();
  situation.camera_forward = camera_->GetForward();
  adventure_->Update(
      time_delta, situation, GetBear().GetCharacter(),
      std::span<const SceneEvent>(events_.GetAll()).subspan(first_event));
  for (const Happening& happening : adventure_->TakeHappenings()) {
    events_.Push(happening);
  }
  for (const OpenSea::Wake& wake : adventure_->TakeWakes()) {
    world_->DisturbWater(wake.position, wake.radius, wake.amount);
  }
}

Camera::FollowTarget Scene::CameraTarget() const {
  const BearCharacter& character = GetBear().GetCharacter();
  Camera::FollowTarget target;
  target.position = GetBear().GetPosition();
  target.direction = GetBear().GetDirection();
  target.velocity = character.GetVelocity();
  target.airborne = character.IsAirborne();
  return target;
}

void Scene::Restart() {
  if (start_.kind != Start::Kind::kRaceTrack &&
      opening_quest_->HasCompleted()) {
    start_ = rest_place_;
  }
  SetBearStart(GetBear());
  actors_->Restart();
  camera_->SnapBehind(CameraTarget());
  // The ground at the start may have been streamed out of the physics world
  world_->EnsureCollision(GetBear().GetPosition(), camera_->GetPosition());
  quests_->Abort();
  BeginStory();
  adventure_->Restart();
  events_.Clear();
  last_stage_ = race_quest_->GetStage();
  at_start_ = false;
  jump_blocked_ = false;
  renderer_->Place(*quests_);
}

void Scene::SetViewportSize(int width, int height) {
  camera_->SetViewportSize(width, height);
}

void Scene::InitPhysicsBodies() {
  // Ground under the sea (a large box whose top face is at y = -5), far out
  // where the sea floor of the world ends
  physics_world_->CreateStaticBox(vec3(0.0f, -6.0f, 0.0f),
                                  vec3(1000.0f, 1.0f, 1000.0f));

  // There is no wall at the start: the finish line is a trigger (see
  // InitFinishLine) and the checkpoints keep the bear from going backwards (the
  // bear starts a bit behind the line, see InitStart)
  // The terrain and the trees are added by the world (streamed around the
  // bear), the animals by Actors
}

void Scene::InitFinishLine(Geometry* board) {
  float half_length = 0.0f;
  for (const vec3& vertex : board->GetModel().meshes[0].vertices) {
    half_length = std::max(half_length, std::abs(vertex.x));
  }
  finish_line_trigger_ =
      rules::MakeFinishLine(board->model_matrix, half_length);
}

}  // namespace bibo::scene
