#include "Adventure.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>
#include <utility>
#include <variant>

#include "../Util/Math.hpp"
#include "../World/Vegetation.hpp"
#include "../World/World.hpp"
#include "CreatureRenderer.hpp"
#include "Places.hpp"

namespace bibo::scene {

using glm::quat;
using glm::vec2;
using glm::vec3;
using math::Flat;
using math::kUp;
using std::string;
using std::to_string;
using Type = Happening::Type;

namespace {
const std::uint32_t kEncounterSeed = 20261u, kAmbienceSeed = 613u;
const vec3 kGold(1.0f, 0.62f, 0.1f), kHoney(1.0f, 0.5f, 0.06f),
    kLeafGreen(0.35f, 0.9f, 0.2f), kSalmonPink(1.0f, 0.36f, 0.22f),
    kGrey(0.35f, 0.35f, 0.4f);
const float kHoneycombScale = 0.5f, kStarScale = 0.62f;
// Small things are not drawn further away than this
const float kDrawDistance = 160.0f;
// The bear knows about the chest while it is this close to the sea level
const float kCloseToSea = 4.0f;
const float kGlitterInterval = 0.06f;
// The whale is far away, it is seen within this angle around the middle of the
// screen (cosine)
const float kInView = 0.75f;

const char* PlaceName(world::PointOfInterest::Kind kind) {
  using Kind = world::PointOfInterest::Kind;
  switch (kind) {
    case Kind::kBeach:
      return "A quiet beach";
    case Kind::kSummit:
      return "The lookout on the summit";
    case Kind::kCamp:
      return "A camp in the forest";
    case Kind::kStandingStones:
      return "The standing stones";
    case Kind::kCliffView:
      return "The view from the cliff";
    case Kind::kLookout:
      return "The lookout above the bay";
    case Kind::kBay:
      return "The bay";
    case Kind::kDen:
      return "The den between the boulders";
  }
  return "";
}

OpenSea::Sea MakeSea(const world::World& world) {
  return {.surface = [&world](vec2 at) { return world.GetWaterHeight(at); },
          .depth =
              [&world](vec2 at) {
                return world.GetGenerator().GetSeaLevel() -
                       world.GetGenerator().Height(at);
              }};
}
}  // namespace

Encounters::Island Adventure::MakeIsland() {
  const world::WorldGenerator& generator = world_.GetGenerator();
  Encounters::Island island;
  island.walkable = [&generator](vec2 at, float& height) {
    height = generator.Height(at);
    return places::IsWalkable(generator, at);
  };
  island.surface = [this, &generator](vec2 at) {
    return std::max(generator.Height(at), world_.GetWaterHeight(at));
  };
  island.deep_water = [this, &generator](vec2 at) {
    // For the whole whale, and not under a floe
    const float reach = Encounters::kWhaleScale;
    for (vec2 side : {vec2(0.0f), vec2(reach, 0.0f), vec2(-reach, 0.0f),
                      vec2(0.0f, reach), vec2(0.0f, -reach)}) {
      if (generator.Height(at + side) > generator.GetSeaLevel() - 3.5f) {
        return false;
      }
    }
    return std::ranges::none_of(sea_.GetFloes(), [&](const places::Floe& floe) {
      return distance(Flat(floe.center), at) < floe.radius + 1.5f * reach;
    });
  };
  island.sight = [&generator](vec3 from, vec3 to) {
    return places::HasSight(generator, from, to);
  };
  island.honeycomb = [this](vec3 position, vec3& honeycomb) {
    const int closest = honeycombs_.FindClosest(position);
    if (closest < 0) {
      return false;
    }
    honeycomb = honeycombs_.GetSpot(closest);
    return true;
  };
  return island;
}

Adventure::Adventure(const world::World& world, physics::PhysicsWorld& physics)
    : world_(world),
      physics_(physics),
      feedback_([this](vec3 position) { return GroundColor(position); }),
      honeycombs_(places::FindHoneycombs(world.GetGenerator())),
      sea_(places::FindFloes(world.GetGenerator(), OpenSea::kFloeCount),
           MakeSea(world)),
      encounters_(MakeIsland(), kEncounterSeed),
      ambience_({.land =
                     [&world](vec2 at, float& height) {
                       height = world.GetGenerator().Height(at);
                       return places::IsWalkable(world.GetGenerator(), at);
                     },
                 .forest =
                     [&world](vec2 at) {
                       return world::ForestDensity(world.GetGenerator(), at);
                     }},
                kAmbienceSeed),
      visited_(world.GetGenerator().GetLandmarks().GetPointsOfInterest().size(),
               '0') {
  // The bear walks on the floes and bumps into the chest as they are drawn
  auto add_body = [this](CreatureModel model, vec3 position, quat rotation,
                         float scale) {
    const world::VegetationMesh mesh = BuildCreatureModel(model);
    std::vector<vec3> vertices;
    for (const world::VegetationVertex& vertex : mesh.vertices) {
      vertices.push_back(vertex.position);
    }
    bodies_.push_back(physics_.CreateStaticMesh(
        &vertices[0].x, static_cast<unsigned int>(vertices.size()),
        mesh.indices.data(), static_cast<unsigned int>(mesh.indices.size() / 3),
        scale, position, rotation));
  };
  for (const places::Floe& floe : sea_.GetFloes()) {
    add_body(CreatureModel::kIceFloe, floe.center,
             glm::angleAxis(floe.yaw, kUp), floe.radius);
  }
  if (sea_.HasChest()) {
    add_body(CreatureModel::kChest, sea_.GetChestPosition(),
             sea_.GetChestRotation(), OpenSea::kChestScale);
  }
}

Adventure::~Adventure() {
  for (physics::BodyHandle body : bodies_) {
    physics_.RemoveBody(body);
  }
}

vec3 Adventure::GroundColor(vec3 position) const {
  const world::WorldGenerator& world = world_.GetGenerator();
  // On an ice floe
  if (world.Height(Flat(position)) < world.GetSeaLevel()) {
    return vec3(0.8f, 0.87f, 0.95f);
  }
  const world::SurfaceMaterial material = world.Material(position, kUp);
  const float snow = world.SnowCover(position, kUp, 1.0f, material);
  const vec3 ground = glm::mix(vec3(0.24f, 0.18f, 0.12f),
                               vec3(0.5f, 0.42f, 0.28f), material.sand);
  return glm::mix(ground, vec3(0.8f, 0.87f, 0.95f),
                  std::clamp(snow, 0.0f, 1.0f));
}

void Adventure::AnswerQuests(const Situation& situation, vec3 bear,
                             std::span<const SceneEvent> events) {
  auto accepted = [&] {
    if (situation.partner) {
      effects_.Burst(*situation.partner, kGold, 16, 4.0f);
    }
  };
  auto completed = [&] {
    effects_.Confetti(bear + kUp * 1.2f, 110);
    effects_.Ring(bear, kGold, 5.0f, false);
  };
  auto reached = [&](vec3 color, const string& text) {
    effects_.Ring(bear - kUp * (BearCharacter::GroundOffset() - 0.15f), color,
                  5.0f, true);
    effects_.Burst(bear + kUp * 0.5f, color, 24, 7.0f);
    PopUp(text);
  };
  for (const SceneEvent& event : events) {
    if (const auto* race = std::get_if<RaceQuest::Event>(&event)) {
      switch (*race) {
        case RaceQuest::Event::kAccepted:
          accepted();
          break;
        case RaceQuest::Event::kCheckpoint:
          reached(kLeafGreen, "Checkpoint " + to_string(situation.checkpoint) +
                                  "/" + to_string(situation.checkpoint_count));
          break;
        case RaceQuest::Event::kCompleted:
          completed();
          achievements_.Add(Statistic::kRacesWon);
          if (situation.race_time < Achievements::kFastLap) {
            achievements_.Add(Statistic::kFastRaces);
          }
          unsaved_ = true;
          break;
        case RaceQuest::Event::kFailed:
          effects_.Dust(bear, kGrey, 0.8f);
          break;
        default:
          break;
      }
    } else if (const auto* salmon = std::get_if<SalmonQuest::Event>(&event)) {
      switch (*salmon) {
        case SalmonQuest::Event::kAccepted:
          accepted();
          break;
        case SalmonQuest::Event::kEaten:
          reached(kSalmonPink, "+" + to_string(SalmonQuest::kSalmonPoints));
          break;
        case SalmonQuest::Event::kCompleted:
          completed();
          achievements_.Add(Statistic::kFishingTrips);
          unsaved_ = true;
          break;
        default:
          break;
      }
    } else if (const auto* stones = std::get_if<StonesQuest::Event>(&event)) {
      switch (*stones) {
        case StonesQuest::Event::kAccepted:
          accepted();
          break;
        case StonesQuest::Event::kArrived:
          reached(kLeafGreen, "The stone circle!");
          break;
        case StonesQuest::Event::kCompleted:
          completed();
          achievements_.Add(Statistic::kStonesReports);
          unsaved_ = true;
          break;
        default:
          break;
      }
    }
  }
}

void Adventure::CountHappenings(std::size_t first) {
  using Kind = Notice::Kind;
  for (std::size_t i = first; i < happenings_.size(); ++i) {
    const Happening happening = happenings_[i];
    bool save = true;
    switch (happening.type) {
      case Type::kJump:
        achievements_.Add(Statistic::kJumps);
        save = false;
        break;
      case Type::kKnockedOver:
        achievements_.Add(Statistic::kHedgehogs);
        break;
      case Type::kLetter:
        achievements_.Raise(Statistic::kLetters,
                            static_cast<float>(sea_.GetLettersFound()));
        notices_.Push({Kind::kLetter,
                       "Letter " + to_string(sea_.GetLettersFound()) + " of " +
                           to_string(sea_.GetLetterCount()),
                       OpenSea::GetLetter(happening.index)});
        break;
      case Type::kChestLocked:
        notices_.Push({Kind::kInfo, "The captain's chest",
                       "It is locked. The captain's letters may help: " +
                           to_string(sea_.GetLettersFound()) + " of " +
                           to_string(sea_.GetLetterCount()) + " found."});
        save = false;
        break;
      case Type::kChestOpened:
        achievements_.Add(Statistic::kTreasures);
        notices_.Push({Kind::kHoney, "The captain's flippers",
                       "They make you swim a lot faster"});
        break;
      case Type::kStarFalls:
        notices_.Push(
            {Kind::kInfo, "A falling star!", "Find it before it goes out"});
        save = false;
        break;
      case Type::kStarFound:
        achievements_.Add(Statistic::kStars);
        star_power_ = kStarPower;
        PopUp("Star power!");
        break;
      case Type::kFireflies:
        if (happening.index == 0) {
          notices_.Push({Kind::kInfo, "Fireflies",
                         "Follow them, they know where the honey is"});
          save = false;
        } else {
          achievements_.Add(Statistic::kFireflies);
        }
        break;
      case Type::kWhale:
        whale_seen_ = false;
        save = false;
        break;
      case Type::kDolphins:
        achievements_.Add(Statistic::kDolphins);
        break;
      default:
        save = false;
        break;
    }
    unsaved_ = unsaved_ || save;
  }
}

void Adventure::VisitPlaces(vec3 bear) {
  const world::Landmarks& landmarks = world_.GetGenerator().GetLandmarks();
  const int place = landmarks.PointAt(Flat(bear));
  if (place < 0 || visited_[place] == '1') {
    return;
  }
  visited_[place] = '1';
  achievements_.Raise(Statistic::kPlaces,
                      static_cast<float>(std::ranges::count(visited_, '1')));
  notices_.Push({Notice::Kind::kInfo, "New place discovered",
                 PlaceName(landmarks.GetPointsOfInterest()[place].kind)});
  unsaved_ = true;
}

void Adventure::TellAchievements() {
  for (std::size_t achievement : achievements_.TakeUnlocked()) {
    const Achievements::Definition& definition =
        Achievements::GetDefinitions()[achievement];
    notices_.Push(
        {Notice::Kind::kAchievement, definition.title, definition.text});
    happenings_.push_back({Type::kAchievement});
    unsaved_ = true;
  }
}

void Adventure::Update(float time_delta, const Situation& situation,
                       const BearCharacter& bear,
                       std::span<const SceneEvent> events) {
  if (time_delta <= 0.0f) {
    return;
  }
  const vec3 position = bear_ = bear.GetPosition();
  const bool standing = bear.GetState() == BearCharacter::State::kControl;
  on_quest_ = situation.on_quest;
  at_sea_ = bear.IsSwimming() ||
            position.y - BearCharacter::GroundOffset() <
                world_.GetGenerator().GetSeaLevel() + kCloseToSea;
  const std::size_t first = happenings_.size();

  effects_.Update(time_delta);
  BearFeedback::State state;
  state.paws = position - kUp * BearCharacter::GroundOffset();
  state.head = bear.GetHeadPosition();
  state.velocity = bear.GetVelocity();
  state.airborne = bear.IsAirborne();
  state.swimming = bear.IsSwimming();
  state.knocked_over = !standing;
  state.water_depth = bear.GetWaterDepth();
  feedback_.Update(time_delta, state, effects_, happenings_);
  AnswerQuests(situation, position, events);

  // The honey: a card for what it gives, otherwise the number pops up
  const bool in_control = playing_ && situation.in_control;
  const bool can_collect = standing && in_control;
  for (int index : honeycombs_.Update(time_delta, position, can_collect)) {
    const vec3 at = honeycombs_.GetSpot(index);
    effects_.Burst(at, kHoney, 26, 5.5f);
    effects_.Ring(at, kHoney, 1.8f, false);
    happenings_.push_back({Type::kHoneycomb, 1.0f, honeycombs_.GetRow()});
    const int count = honeycombs_.GetCollectedCount();
    achievements_.Raise(Statistic::kHoneycombs, static_cast<float>(count));
    PopUp("Honeycomb " + to_string(count) + "/" +
          to_string(honeycombs_.GetCount()));
    if (count == 1) {
      notices_.Push({Notice::Kind::kHoney, "Honey!",
                     "It makes you stronger with every " +
                         to_string(Honeycombs::kPerkStep) + " honeycombs"});
    }
    if (const Honeycombs::Perk* perk = Honeycombs::FindPerk(count)) {
      notices_.Push({Notice::Kind::kHoney, perk->title, perk->text});
      happenings_.push_back({Type::kPerk});
      effects_.Ring(position, kGold, 4.5f, false);
    }
    unsaved_ = true;
  }

  sea_.Update(time_delta,
              {.bear = position,
               .swimming = bear.IsSwimming(),
               .can_collect = can_collect},
              effects_, happenings_);
  Encounters::Situation roaming;
  roaming.bear = position;
  roaming.heading = situation.camera_forward;
  roaming.roaming = can_collect && !situation.on_quest;
  encounters_.Update(time_delta, roaming, effects_, happenings_);
  ambience_.Update(time_delta, position, effects_);
  if (!playing_) {
    return;
  }
  CountHappenings(first);

  // The whale counts once it was seen
  if (encounters_.GetKind() == Encounters::Kind::kWhale && !whale_seen_ &&
      encounters_.GetWhaleRise() > 0.9f) {
    const vec3 to_whale = encounters_.GetPosition() - situation.camera;
    if (dot(normalize(to_whale), normalize(situation.camera_forward)) >
        kInView) {
      whale_seen_ = true;
      achievements_.Add(Statistic::kWhales);
    }
  }
  if (bear.IsSwimming()) {
    achievements_.Add(Statistic::kSwum,
                      length(Flat(bear.GetVelocity())) * time_delta);
    if (!told_about_sea_ && situation.in_control && sea_.GetLetterCount() > 0 &&
        sea_.GetLettersFound() == 0) {
      told_about_sea_ = true;
      notices_.Push({Notice::Kind::kInfo, "A glint out at sea",
                     "What drifts over there, off the coast?"});
    }
  }
  if (situation.ate_salmon) {
    achievements_.Add(Statistic::kSalmon);
    unsaved_ = true;
  }
  VisitPlaces(position);
  TellAchievements();

  // A star makes the bear fast, but not in the race
  star_power_ =
      situation.racing ? 0.0f : std::max(0.0f, star_power_ - time_delta);
  const bool golden = honeycombs_.GetCollectedCount() >= Honeycombs::kCount;
  glitter_time_ += time_delta;
  if ((star_power_ > 0.0f || golden) && glitter_time_ > kGlitterInterval &&
      length(bear.GetVelocity()) > 2.0f) {
    glitter_time_ = 0.0f;
    effects_.Glitter(position - kUp * 0.3f, kGold, 0.7f);
  }
  notices_.Update(time_delta, in_control);
  pop_.time_left = std::max(0.0f, pop_.time_left - time_delta);
}

std::vector<Happening> Adventure::TakeHappenings() {
  return std::exchange(happenings_, {});
}

void Adventure::Restart() {
  effects_.Clear();
  feedback_.Reset();
  honeycombs_.Reset();
  sea_.Reset();
  encounters_.Reset();
  happenings_.clear();
  pop_ = Pop();
  star_power_ = 0.0f;
}

BearAbilities Adventure::GetAbilities() const {
  BearAbilities abilities = honeycombs_.GetAbilities();
  if (sea_.IsChestOpened()) {
    abilities.swimming *= kFlippers;
  }
  if (star_power_ > 0.0f) {
    abilities.running *= kStarSpeed;
  }
  return abilities;
}

std::optional<Adventure::Goal> Adventure::GetGoal() const {
  if (on_quest_) {
    return std::nullopt;
  }
  if (encounters_.HasLanded()) {
    return Goal{"Find the fallen star", encounters_.GetPosition(),
                encounters_.GetStarTimeLeft()};
  }
  if (encounters_.GetKind() == Encounters::Kind::kWhale &&
      encounters_.GetTime() > 2.0f) {
    return Goal{"A whale is blowing out at sea!", encounters_.GetPosition()};
  }
  if (sea_.IsChestKnown() && at_sea_) {
    return Goal{"Find the captain's chest on the farthest ice floe",
                sea_.GetChestPosition()};
  }
  return std::nullopt;
}

void Adventure::Place(CreatureRenderer& creatures, vec3 eye) const {
  auto close = [eye](vec3 position) {
    return distance(position, eye) < kDrawDistance;
  };
  for (int i = 0; i < honeycombs_.GetCount(); ++i) {
    const vec3 position = honeycombs_.GetPosition(i);
    if (!honeycombs_.IsCollected(i) && close(position)) {
      creatures.Add(CreatureModel::kHoneycomb, position,
                    honeycombs_.GetRotation(i), kHoneycombScale);
    }
  }
  for (const places::Floe& floe : sea_.GetFloes()) {
    creatures.Add(CreatureModel::kIceFloe, floe.center,
                  glm::angleAxis(floe.yaw, kUp), floe.radius);
  }
  for (int i = 0; i < sea_.GetLetterCount(); ++i) {
    const vec3 position = sea_.GetBottlePosition(i);
    if (!sea_.IsBottleFound(i) && close(position)) {
      creatures.Add(CreatureModel::kBottle, position, sea_.GetBottleRotation(i),
                    OpenSea::kBottleScale);
    }
  }
  if (sea_.HasChest() && close(sea_.GetChestPosition())) {
    const vec3 position = sea_.GetChestPosition();
    const quat rotation = sea_.GetChestRotation();
    creatures.Add(CreatureModel::kChest, position, rotation,
                  OpenSea::kChestScale);
    const float open = -1.9f * math::Smooth(sea_.GetLid());
    creatures.Add(CreatureModel::kChestLid,
                  position + rotation * (kChestHinge * OpenSea::kChestScale),
                  rotation * glm::angleAxis(open, math::kLeft),
                  OpenSea::kChestScale);
  }
  // An animal of the sea: its body, and the tail that bends at its joint
  auto place_swimmer = [&creatures](CreatureModel body, CreatureModel tail,
                                    float joint, vec3 position, quat rotation,
                                    float bend, float scale) {
    creatures.Add(body, position, rotation, scale);
    creatures.Add(tail, position + rotation * vec3(0.0f, 0.0f, joint * scale),
                  rotation * glm::angleAxis(bend, math::kLeft), scale);
  };
  for (const OpenSea::Dolphin& dolphin : sea_.GetDolphins()) {
    if (dolphin.visible) {
      place_swimmer(CreatureModel::kDolphin, CreatureModel::kDolphinTail,
                    kDolphinTailJoint, dolphin.position, dolphin.rotation,
                    dolphin.bend, OpenSea::kDolphinScale);
    }
  }
  if (encounters_.GetKind() == Encounters::Kind::kStar) {
    const float turn = 1.6f * encounters_.GetTime();
    creatures.Add(CreatureModel::kStar, encounters_.GetPosition(),
                  glm::angleAxis(turn, kUp), kStarScale);
  } else if (encounters_.GetKind() == Encounters::Kind::kWhale) {
    const vec3 ahead = encounters_.GetWhaleDirection();
    const float scale = Encounters::kWhaleScale;
    const vec3 position =
        encounters_.GetPosition() -
        kUp * (scale * glm::mix(0.5f, 0.1f, encounters_.GetWhaleRise()));
    const float pitch = encounters_.GetWhalePitch();
    const quat rotation = glm::angleAxis(std::atan2(ahead.x, ahead.z), kUp) *
                          glm::angleAxis(pitch, math::kLeft);
    place_swimmer(CreatureModel::kWhale, CreatureModel::kWhaleTail,
                  kWhaleTailJoint, position, rotation,
                  0.08f * std::sin(1.4f * encounters_.GetTime()) + 0.3f * pitch,
                  scale);
  }
  for (const Ambience::Butterfly& butterfly : ambience_.GetButterflies()) {
    if (butterfly.scale <= 0.0f) {
      continue;
    }
    const CreatureModel wing = butterfly.blue
                                   ? CreatureModel::kButterflyWingBlue
                                   : CreatureModel::kButterflyWingOrange;
    const quat body = glm::angleAxis(butterfly.yaw, kUp);
    creatures.Add(wing, butterfly.position,
                  body * glm::angleAxis(butterfly.flap, math::kForward),
                  butterfly.scale);
    creatures.Add(
        wing, butterfly.position,
        body * glm::angleAxis(math::kPi - butterfly.flap, math::kForward),
        butterfly.scale);
  }
}

bool Adventure::TakeUnsaved() { return std::exchange(unsaved_, false); }

void Adventure::Save(SaveFile& file) const {
  file.Set("honeycombs", honeycombs_.Save());
  file.Set("letters", sea_.SaveLetters());
  file.Set("chest_opened", sea_.IsChestOpened() ? 1.0f : 0.0f);
  file.Set("places", visited_);
  for (std::size_t i = 0; i < kStatisticCount; ++i) {
    const Statistic statistic = static_cast<Statistic>(i);
    file.Set(string("count_") + Achievements::GetName(statistic),
             achievements_.Get(statistic));
  }
  string unlocked;
  for (std::size_t i = 0; i < Achievements::GetDefinitions().size(); ++i) {
    if (achievements_.IsUnlocked(i)) {
      unlocked += (unlocked.empty() ? "" : " ") +
                  string(Achievements::GetDefinitions()[i].id);
    }
  }
  file.Set("achievements", unlocked);
}

void Adventure::Load(const SaveFile& file) {
  honeycombs_.Load(file.Get("honeycombs"));
  sea_.Load(file.Get("letters"), file.GetNumber("chest_opened") > 0.0f);
  const string places = file.Get("places");
  for (std::size_t i = 0; i < visited_.size() && i < places.size(); ++i) {
    visited_[i] = places[i] == '1' ? '1' : '0';
  }
  // First the ones the player knows about, so that they are not told again
  std::istringstream unlocked(file.Get("achievements"));
  for (string id; unlocked >> id;) {
    achievements_.Restore(id);
  }
  for (std::size_t i = 0; i < kStatisticCount; ++i) {
    const Statistic statistic = static_cast<Statistic>(i);
    achievements_.Raise(
        statistic,
        file.GetNumber(string("count_") + Achievements::GetName(statistic)));
  }
}

}  // namespace bibo::scene
