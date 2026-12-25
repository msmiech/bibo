#include "OpeningCast.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "../Util/Math.hpp"

namespace bibo::scene {

using glm::vec2;
using glm::vec3;
using math::Flat;
using QuestStage = OpeningQuest::Stage;

namespace {
const std::uint32_t kSeed = 90210u;
// They stand this far in front of the bear when they talk to it, and this far
// to the sides
const float kTalkAhead = 3.1f, kTalkApart = 0.85f;
// They come from here along the trail to the den
const float kArrivalDistance = 15.0f;
// Along the trail they run on its sides; as fast as the bear, but not slower
// than they trot
const float kTrailSide = 0.75f, kRunSpeed = 11.5f, kCatchUp = 1.6f;
// The nose of the whale is this far on the land from the middle of the bay
const float kNoseInland = 2.5f;
// Where the raccoons push the whale: beside its nose, this far to the sides
const float kPushSide = 2.0f, kHelpSide = 3.1f;
// Watching it swim away, beside and a bit behind the bear (inland, to the
// sides)
const glm::vec2 kGuideWatches = {0.9f, 2.2f}, kHelperWatches = {1.9f, 4.2f};
// The bear needs this long to stop when the player does not move it any more
const float kStopTime = 0.7f;
// Where the others stand in the bay: towards the sea, to the right (seen from
// the land). The bear comes from the land, it pushes in the middle.
const vec2 kHelperSpots[OpeningCast::kHelpers] = {{0.0f, -3.4f}, {0.2f, 3.4f}};
const vec2 kSquirrelSpots[OpeningCast::kSquirrels] = {
    {-4.0f, 6.2f}, {-4.6f, -6.0f}, {-1.0f, 8.0f}};
const vec2 kBadgerSpots[OpeningCast::kBadgers] = {{-1.8f, 5.6f},
                                                  {-1.4f, -6.4f}};
const vec2 kGullSpots[OpeningCast::kGulls] = {
    {1.0f, 10.5f}, {1.6f, -10.0f}, {0.4f, -13.0f}, {1.8f, 13.5f}};
// They go this far inland when they go home, and are gone when nobody sees them
// or when they are this far away from the bear
const float kHomeward = 34.0f, kGoneDistance = 45.0f;

vec2 DirectionTo(vec2 from, vec2 to, vec2 otherwise) {
  const float away = distance(from, to);
  return away > 1e-3f ? (to - from) / away : otherwise;
}

vec2 RightOf(vec2 direction) { return vec2(-direction.y, direction.x); }
}  // namespace

OpeningCast::OpeningCast(Stage stage, const Island& island)
    : stage_(std::move(stage)),
      up_(stage_.trail_up),
      down_(stage_.trail_down),
      whale_(island.ground, island.water) {
  raccoons_.emplace_back(island.raccoons, kSeed);
  raccoons_.emplace_back(island.raccoons, kSeed + 1u, kMoGirth);
  for (std::uint32_t i = 0; i < kHelpers; ++i) {
    raccoons_.emplace_back(island.raccoons, kSeed + 2u + i);
  }
  for (int i = 0; i < kSquirrels; ++i) {
    squirrels_.emplace_back(island.wild);
  }
  for (int i = 0; i < kBadgers; ++i) {
    badgers_.emplace_back(island.wild);
  }
  for (int i = 0; i < kGulls; ++i) {
    seagulls_.emplace_back(island.shore, island.surface);
  }
}

vec2 OpeningCast::InBay(float to_sea, float right) const {
  return stage_.bay + stage_.to_sea * to_sea + RightOf(stage_.to_sea) * right;
}

void OpeningCast::Reset(bool playing) {
  up_.Reset();
  down_.Reset();
  for (Raccoon& raccoon : raccoons_) {
    raccoon.Reset();
  }
  for (Squirrel& squirrel : squirrels_) {
    squirrel.Leave();
  }
  for (Badger& badger : badgers_) {
    badger.Leave();
  }
  for (Seagull& gull : seagulls_) {
    gull.Leave();
  }
  whale_.Leave();
  quest_stage_ = QuestStage::kIdle;
  gathered_ = dispersing_ = false;
  if (playing) {
    Gather();
  }
}

void OpeningCast::Gather() {
  whale_.Strand(InBay(-kNoseInland, 0.0f), stage_.to_sea);
  const vec3 head = whale_.GetFacePosition();
  for (int i = 0; i < kHelpers; ++i) {
    raccoons_[2 + i].AppearAt(InBay(kHelperSpots[i].x, kHelperSpots[i].y),
                              Flat(head));
  }
  std::uint32_t seed = kSeed + 20u;
  for (std::size_t i = 0; i < squirrels_.size(); ++i) {
    squirrels_[i].Gather(InBay(kSquirrelSpots[i].x, kSquirrelSpots[i].y), head,
                         ++seed);
  }
  for (std::size_t i = 0; i < badgers_.size(); ++i) {
    badgers_[i].Gather(InBay(kBadgerSpots[i].x, kBadgerSpots[i].y), head,
                       ++seed);
  }
  for (std::size_t i = 0; i < seagulls_.size(); ++i) {
    seagulls_[i].Settle(InBay(kGullSpots[i].x, kGullSpots[i].y), ++seed);
  }
  gathered_ = true;
}

void OpeningCast::LeadAlong(const TrailGuide& trail) {
  for (int i = 0; i < 2; ++i) {
    Raccoon& guide = raccoons_[i];
    // Mo is a bit behind
    const vec2 spot = trail.PointAt(trail.GetAlong() + kLead - 1.6f * i,
                                    i == 0 ? kTrailSide : -kTrailSide);
    const float gap = distance(spot, Flat(guide.GetPosition()));
    guide.GoTo(spot, std::clamp(kCatchUp * gap + 1.5f, Raccoon::kTrotSpeed,
                                kRunSpeed));
  }
}

void OpeningCast::StandBefore(vec2 bear, vec2 direction, float speed) {
  for (int i = 0; i < 2; ++i) {
    raccoons_[i].GoTo(
        bear + direction * kTalkAhead +
            RightOf(direction) * (i == 0 ? kTalkApart : -kTalkApart),
        speed);
  }
}

void OpeningCast::Guide(const OpeningQuest& quest, const Viewer& viewer) {
  const vec2 bear = Flat(viewer.bear);
  const QuestStage stage = quest.GetStage();
  const bool entered = stage != quest_stage_;
  switch (stage) {
    case QuestStage::kIdle:
    case QuestStage::kSleeping:
      break;
    case QuestStage::kWaking:
      if (entered) {
        for (int i = 0; i < 2; ++i) {
          raccoons_[i].AppearAt(
              up_.PointAt(kArrivalDistance + 2.0f * static_cast<float>(i),
                          i == 0 ? kTrailSide : -kTrailSide),
              stage_.den);
        }
      }
      StandBefore(stage_.den, stage_.den_facing, 1.3f * Raccoon::kTrotSpeed);
      break;
    case QuestStage::kFollowing:
      LeadAlong(up_);
      break;
    case QuestStage::kSunrise: {
      // Beside the bear, they look at the sun too
      const vec2 view = Flat(viewer.bear_direction);
      for (int i = 0; i < 2; ++i) {
        raccoons_[i].GoTo(bear + RightOf(view) * (i == 0 ? 2.0f : -2.0f),
                          1.4f * Raccoon::kTrotSpeed);
      }
      break;
    }
    case QuestStage::kDescending:
      LeadAlong(down_);
      break;
    case QuestStage::kMeeting:
      // Between the bear, when it stopped, and the whale
      if (entered || quest.GetStageTime() < kStopTime) {
        meeting_ = bear;
        meeting_direction_ =
            DirectionTo(bear, Flat(whale_.GetNose()), stage_.to_sea);
      }
      StandBefore(meeting_, meeting_direction_, 1.8f * Raccoon::kTrotSpeed);
      break;
    case QuestStage::kPushing: {
      const vec2 nose = Flat(whale_.GetNose());
      for (int i = 0; i < 2; ++i) {
        raccoons_[i].GoTo(
            nose + stage_.to_sea * 0.5f +
                RightOf(stage_.to_sea) * (i == 0 ? kPushSide : -kPushSide),
            1.5f * Raccoon::kTrotSpeed);
      }
      break;
    }
    case QuestStage::kRescued:
      if (entered) {
        meeting_ = bear;
      }
      for (int i = 0; i < 2; ++i) {
        raccoons_[i].GoTo(meeting_ - stage_.to_sea * kGuideWatches.x +
                              RightOf(stage_.to_sea) *
                                  (i == 0 ? kGuideWatches.y : -kGuideWatches.y),
                          Raccoon::kTrotSpeed);
      }
      break;
    case QuestStage::kFarewell:
      if (entered) {
        meeting_ = bear;
      }
      // On the dry side of the bear
      StandBefore(meeting_, -stage_.to_sea, 1.5f * Raccoon::kTrotSpeed);
      break;
  }
  const bool pushing = stage == QuestStage::kPushing && whale_.IsMoving();
  for (int i = 0; i < 2; ++i) {
    raccoons_[i].SetPushing(stage == QuestStage::kPushing &&
                            (pushing || quest.GetStageTime() > 2.0f));
  }
}

void OpeningCast::Help(const OpeningQuest& quest, const Viewer& viewer) {
  const QuestStage stage = quest.GetStage();
  for (int i = 0; i < kHelpers; ++i) {
    Raccoon& helper = raccoons_[2 + i];
    const float side = i == 0 ? -1.0f : 1.0f;
    if (stage == QuestStage::kPushing) {
      // Behind Pip and Mo
      helper.GoTo(Flat(whale_.GetNose()) + stage_.to_sea * 1.7f +
                      RightOf(stage_.to_sea) * (side * kHelpSide),
                  1.5f * Raccoon::kTrotSpeed);
    } else if (stage == QuestStage::kRescued && stage != quest_stage_) {
      helper.GoTo(Flat(viewer.bear) - stage_.to_sea * kHelperWatches.x +
                      RightOf(stage_.to_sea) * (side * kHelperWatches.y),
                  Raccoon::kTrotSpeed);
    }
    // They tried to push it before the bear came
    helper.SetPushing(stage != QuestStage::kRescued &&
                      stage != QuestStage::kFarewell &&
                      stage != QuestStage::kMeeting);
  }
}

void OpeningCast::Disperse(const Viewer& viewer) {
  if (!dispersing_) {
    dispersing_ = true;
    for (std::size_t i = 0; i < raccoons_.size(); ++i) {
      raccoons_[i].LeaveTo(
          InBay(-kHomeward, 5.0f * (static_cast<float>(i) - 1.5f)));
    }
    for (Squirrel& squirrel : squirrels_) {
      squirrel.Disperse();
    }
    for (Badger& badger : badgers_) {
      badger.Disperse();
    }
  }
  auto gone = [&](vec3 position) {
    return distance(position, viewer.bear) > kGoneDistance ||
           (viewer.sees && !viewer.sees(position));
  };
  for (Raccoon& raccoon : raccoons_) {
    if (raccoon.IsVisible() && raccoon.GetActivityTime() > 4.0f &&
        gone(raccoon.GetPosition())) {
      raccoon.Reset();
    }
  }
  auto leave = [&](auto& animals) {
    for (auto& animal : animals) {
      if (animal.IsVisible() && gone(animal.GetPosition())) {
        animal.Leave();
      }
    }
  };
  leave(squirrels_);
  leave(badgers_);
  leave(seagulls_);
}

void OpeningCast::Update(float time_delta, const OpeningQuest& quest,
                         const Viewer& viewer) {
  if (time_delta <= 0.0f) {
    return;
  }
  const QuestStage stage = quest.GetStage();
  bear_ = viewer.bear;
  if (quest.IsActive()) {
    if (stage == QuestStage::kFollowing) {
      up_.Update(Flat(bear_));
    } else if (stage == QuestStage::kDescending) {
      down_.Update(Flat(bear_));
    }
    Guide(quest, viewer);
    Help(quest, viewer);
  } else if (gathered_) {
    Disperse(viewer);
  }

  // The bear pushes the whale with its head, everybody helps
  const bool pushed = stage == QuestStage::kPushing &&
                      dot(Flat(viewer.bear_heading), stage_.to_sea) > 0.35f &&
                      whale_.IsAtNose(viewer.bear, 1.35f);
  whale_.Update(time_delta, pushed);

  // Everybody looks at what matters
  const vec3 whale_face = whale_.IsVisible() ? whale_.GetFacePosition()
                                             : vec3(InBay(60.0f, 0.0f), 0.0f);
  const bool watch_whale =
      stage == QuestStage::kPushing || stage == QuestStage::kRescued;
  for (std::size_t i = 0; i < raccoons_.size(); ++i) {
    const bool guide = i < 2;
    vec3 look = viewer.bear_head;
    if (stage == QuestStage::kSunrise && guide) {
      look = viewer.bear + 60.0f * viewer.bear_direction;
    } else if (watch_whale ||
               (!guide && quest.IsActive() && stage != QuestStage::kMeeting &&
                stage != QuestStage::kFarewell)) {
      look = vec3(whale_face.x, raccoons_[i].GetFacePosition().y, whale_face.z);
    }
    raccoons_[i].Update(time_delta, look);
  }
  auto live = [&](auto& animals) {
    for (auto& animal : animals) {
      if (animal.IsVisible()) {
        if constexpr (requires { animal.SetFocus(whale_face); }) {
          animal.SetFocus(whale_face);
          animal.Watch(viewer.bear_head);
        } else {
          animal.Watch(viewer.bear);
        }
        animal.Update(time_delta);
      }
    }
  };
  live(squirrels_);
  live(badgers_);
  live(seagulls_);
  quest_stage_ = stage;
}

void OpeningCast::Describe(OpeningQuest::Situation& situation) const {
  const vec2 bear = Flat(bear_);
  situation.guides_here = true;
  for (int i = 0; i < 2; ++i) {
    situation.guides_here =
        situation.guides_here &&
        raccoons_[i].GetActivity() == Raccoon::Activity::kWaiting &&
        raccoons_[i].GetActivityTime() > 0.35f;
  }
  situation.trail_progress = quest_stage_ == QuestStage::kDescending
                                 ? down_.GetProgress()
                                 : up_.GetProgress();
  situation.at_lookout = distance(bear, stage_.lookout) < kLookoutRadius;
  situation.at_bay = whale_.IsVisible() &&
                     distance(bear, Flat(whale_.GetNose())) < kWhaleRadius;
  situation.whale_progress = whale_.GetProgress();
  situation.whale_gone = !whale_.IsVisible();
}

vec2 OpeningCast::PointAhead(float distance) const {
  const TrailGuide& trail =
      quest_stage_ == QuestStage::kDescending ? down_ : up_;
  return trail.PointAt(trail.GetAlong() + distance);
}

vec2 OpeningCast::GetGoal() const {
  switch (quest_stage_) {
    case QuestStage::kFollowing:
    case QuestStage::kDescending:
      return Flat(raccoons_.front().GetPosition());
    default:
      return Flat(whale_.GetNose());
  }
}

}  // namespace bibo::scene
