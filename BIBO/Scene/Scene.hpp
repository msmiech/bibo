#ifndef BIBO_SCENE_SCENE_HPP_
#define BIBO_SCENE_SCENE_HPP_
#include <GL/glew.h>

#include <glm/gtc/quaternion.hpp>
#include <memory>
#include <vector>

#include "../Physics/Physics.hpp"
#include "../Util/Input.hpp"
#include "../Util/Util.hpp"
#include "../World/DayCycle.hpp"
#include "../World/World.hpp"
#include "Actors.hpp"
#include "Adventure.hpp"
#include "Bear.hpp"
#include "Camera.hpp"
#include "Events.hpp"
#include "GameRules.hpp"
#include "Geometry.hpp"
#include "OpeningQuest.hpp"
#include "QuestDirector.hpp"
#include "RaceQuest.hpp"
#include "SalmonQuest.hpp"
#include "SceneRenderer.hpp"
#include "SceneStart.hpp"
#include "StonesQuest.hpp"

namespace bibo {
namespace scene {
/**
 * The island: the bear and the animals (Actors), the quests (QuestDirector),
 * the objects of the track (finish line, signs, ...) and the world around it
 * (World: the island with its forest, caves, sky, water and snow), drawn by the
 * SceneRenderer. The bear roams freely, swims in the water and catches and eats
 * salmon. The game begins with the OpeningQuest: the bear is woken up in its
 * den, sees the sun rise and pushes a whale back into the sea; the race around
 * the track (RaceQuest), fishing in all pools (SalmonQuest) and exploring the
 * standing stones for Chonk (StonesQuest) are quests, one at a time. The player
 * talks to the closest animal. During the conversations and the cutscenes the
 * scene moves the bear and the camera.
 */
class Scene {
 public:
  using Start = SceneStart;

  Scene(GLFWwindow* window, Shader* shader,
        physics::PhysicsWorld* physics_world, const Start& start = {});
  ~Scene();

  /**
   * @param player What the player does: moves the bear (relative to the
   * camera), jumps and turns the camera
   */
  void Update(float time_delta, const input::PlayerInput& player = {});
  /**
   * Starts the run again: the bear, the animals, the lap and the score
   * go back to the start (R key, game over menu). The start is the den until
   * the opening quest is completed, from then on the last place where the bear
   * could rest (GetRestPlace).
   */
  void Restart();
  /**
   * @return What happened since the last call (e.g. for the sounds and the
   * messages)
   */
  std::vector<SceneEvent> TakeEvents() { return events_.Take(); }

  /**
   * @return false while the camera flies freely (L), then WASD moves the camera
   * instead of the bear
   */
  bool IsCameraLocked() { return camera_->IsLocked(); }
  void LockCamera() { camera_->Lock(); }
  Camera& GetCamera() { return *camera_; }
  /**
   * Size of the rendered image in pixels (e.g. after the window was resized)
   */
  void SetViewportSize(int width, int height);
  world::World& GetWorld() { return *world_; }
  /**
   * The time of the day: it passes while the scene is updated (it goes on after
   * a restart), the sun, the sky and the mist follow it
   */
  world::DayCycle& GetDayCycle() { return day_cycle_; }
  /**
   * @param passing false: the time of the day stands still (e.g. behind the
   * main menu)
   */
  void SetTimePassing(bool passing) { time_passing_ = passing; }
  /**
   * @param playing false: the scene is behind the main menu. The bear sleeps or
   * rests, the time of the day stands still, nothing is found.
   */
  void SetPlaying(bool playing);
  /**
   * @return The last place where the bear stood on dry and open ground outside
   * of the quests, to go on from there the next time
   */
  const Start& GetRestPlace() const { return rest_place_; }
  const Actors& GetActors() const { return *actors_; }
  Bear& GetBear() { return actors_->GetBear(); }
  const Bear& GetBear() const { return actors_->GetBear(); }
  const QuestDirector& GetQuests() const { return *quests_; }
  /**
   * What there is to find and to achieve outside of the quests
   */
  Adventure& GetAdventure() { return *adventure_; }
  const Adventure& GetAdventure() const { return *adventure_; }
  const OpeningQuest& GetOpeningQuest() const { return *opening_quest_; }
  const RaceQuest& GetRaceQuest() const { return *race_quest_; }
  const SalmonQuest& GetSalmonQuest() const { return *salmon_quest_; }
  const StonesQuest& GetStonesQuest() const { return *stones_quest_; }
  /**
   * @return Who the bear talks to, or would talk to when the player presses the
   * button, nullptr if nobody
   */
  const TalkPartner* GetTalkPartner() const;
  /**
   * Draws the scene (for render::Renderer)
   */
  SceneRenderer& GetRenderer() { return *renderer_; }

  /**
   * @return true if the bear is in the water (swimming or wading deep), the
   * race is lost then
   */
  bool IsBearInWater() const;
  /**
   * @return Points of the salmon quest (the salmon the bear ate on it, none
   * outside of the quest)
   */
  int GetScore() const { return salmon_quest_->GetScore(); }
  int GetSalmonEaten() const { return salmon_quest_->GetEatenCount(); }
  int GetPoolCount() const {
    return static_cast<int>(actors_->GetSalmon().GetPools().size());
  }

 private:
  void InitPhysicsBodies();
  void InitWorld(const aiScene& track, const Bear& bear);
  /**
   * The arrows on the signs of the track (world::TrackLayout)
   */
  void InitSigns(const aiScene& track, Texture* texture);
  /**
   * @param board The finish line (geometry), the trigger goes along it across
   * the track
   */
  void InitFinishLine(Geometry* board);
  /**
   * The start of the bear (start_)
   * @return Where the beaver sits, next to the starting line
   */
  Actors::Homes InitStart(Bear& bear);
  /**
   * Where Reset puts the bear
   */
  void SetBearStart(Bear& bear);
  /**
   * The opening quest from its beginning, or without it
   */
  void BeginStory();
  /**
   * The race, fishing for Mishka and the standing stones for Chonk
   */
  void InitQuests();
  /**
   * @return true if the bear can talk now (standing, not swimming or eating)
   * and is within the distance of a point
   */
  bool CanTalkAt(glm::vec3 position, float distance) const;
  /**
   * The input of the bear: from the player, or from the cutscene and the
   * conversation
   */
  BearInput MakeBearInput(const input::PlayerInput& player);
  /**
   * The input of the bear on the opening quest while the player does not move
   * it, and how it pushes the whale (it stays in front of its nose)
   */
  BearInput MakeOpeningInput() const;
  glm::vec3 GuideToWhale(glm::vec3 move) const;
  /**
   * The bear sleeps, yawns or rests (while it is not moved)
   */
  void UpdateRest();
  /**
   * Remembers where the bear is if it could rest there
   */
  void UpdateRestPlace();
  /**
   * The blow of the whale and the water it moves
   */
  void UpdateWhaleEffects();
  /**
   * Turns the bear on the spot towards a direction
   * @return true if it looks there
   */
  bool TurnTowards(glm::vec3 direction, BearInput& input) const;
  /**
   * The race starts at the line, looking along the track (also if the bear did
   * not get there in the cutscene, e.g. it was knocked over)
   */
  void PlaceAtStart();
  /**
   * The effects, what the bear finds, the encounters and the achievements
   * @param first_event The first event of this frame in events_
   */
  void UpdateAdventure(float time_delta, std::size_t first_event);
  /**
   * The camera of the conversation and the cutscene (or the camera that follows
   * the bear)
   */
  void UpdateCamera(float time_delta);
  /**
   * The camera of the opening quest
   * @return false while it follows the bear
   */
  bool ShowOpening(float time_delta);
  /**
   * From the front, swinging slowly to both sides; the bear is at the right
   * side of the picture (the menu at the left)
   */
  void ShowResting(glm::vec3 direction, float distance, float time_delta);
  /**
   * The ground under a point (the height field of the world)
   */
  glm::vec3 GroundAt(glm::vec3 position) const;
  // What the camera follows: the bear
  Camera::FollowTarget CameraTarget() const;
  Geometry* AddGeometry(const aiScene* track, const char* node_name,
                        Texture* texture, Texture* normal_map = nullptr);

  Shader* main_shader_;
  physics::PhysicsWorld* physics_world_;
  std::unique_ptr<Camera> camera_;
  std::vector<std::unique_ptr<Texture>> textures_;
  // The objects of the track and its signs
  std::vector<std::unique_ptr<Geometry>> geometries_;
  std::vector<std::unique_ptr<Geometry>> arrows_;
  Geometry* finish_line_;
  std::unique_ptr<world::World> world_;
  world::DayCycle day_cycle_;
  bool time_passing_ = true;
  bool playing_ = true;
  // At the starting line of the race track
  glm::vec3 track_start_ = glm::vec3(0.0f);
  // The bear lies there behind the main menu (kPlace), not at the race track
  Start start_;
  Start rest_place_;
  // The bear lies down when it can (behind the main menu)
  bool lies_down_ = false;
  float swing_time_ = 0.0f;  // of the camera behind the main menu
  std::unique_ptr<Actors> actors_;
  std::unique_ptr<QuestDirector> quests_;
  OpeningQuest* opening_quest_ = nullptr;
  OpeningQuest::Stage last_opening_stage_ = OpeningQuest::Stage::kIdle;
  RaceQuest* race_quest_ = nullptr;
  SalmonQuest* salmon_quest_ = nullptr;
  StonesQuest* stones_quest_ = nullptr;
  std::unique_ptr<Adventure> adventure_;
  std::unique_ptr<SceneRenderer> renderer_;
  EventQueue events_;

  // The race around the track
  rules::FinishLine finish_line_trigger_;
  RaceQuest::Stage last_stage_ = RaceQuest::Stage::kIdle;
  bool at_start_ = false;  // the bear reached the starting line in the cutscene
  bool ate_salmon_ = false;  // in this frame, on the quest or not
  // after a conversation until the jump button is released (it may have
  // answered)
  bool jump_blocked_ = false;
};
}  // namespace scene
}  // namespace bibo

#endif  // BIBO_SCENE_SCENE_HPP_
