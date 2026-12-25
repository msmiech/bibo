#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include "Audio/MusicDirector.hpp"
#include "Audio/MusicPlayer.hpp"
#include "Physics/Physics.hpp"
#include "Render/DebugOutput.hpp"
#include "Render/TextRenderer.hpp"
#include "Scene/Scene.hpp"
#include "UI/Hud.hpp"
#include "UI/Menu.hpp"
#include "Util/Console.hpp"
#include "Util/DemoScript.hpp"
#include "Util/Display.hpp"
#include "Util/FramePacer.hpp"
#include "Util/FrameRecorder.hpp"
#include "Util/Input.hpp"
#include "Util/SaveFile.hpp"
#include "Util/Settings.hpp"

namespace audio = bibo::audio;
namespace display = bibo::display;
namespace input = bibo::input;
namespace physics = bibo::physics;
namespace render = bibo::render;
namespace ui = bibo::ui;
namespace util = bibo::util;
namespace world = bibo::world;
using bibo::DemoScript;
using bibo::FramePacer;
using bibo::FrameRecorder;
using bibo::kFullscreen;
using bibo::kWindowed;
using bibo::SaveFile;
using bibo::Settings;
using bibo::Shader;
using bibo::scene::Adventure;
using bibo::scene::AnimalEvent;
using bibo::scene::Happening;
using bibo::scene::OpeningQuest;
using bibo::scene::RaceQuest;
using bibo::scene::SalmonQuest;
using bibo::scene::Scene;
using bibo::scene::SceneEvent;
using bibo::scene::SceneRenderer;
using bibo::scene::SceneStart;
using bibo::scene::StonesQuest;
using glm::vec2;
using glm::vec3;
using std::cerr;
using std::cout;
using std::endl;
using std::make_unique;
using std::string;
using std::stringstream;
using std::to_string;
using std::unique_ptr;
using std::vector;

unique_ptr<physics::PhysicsWorld> physics_world;

void Initialize();
void Init(GLFWwindow* window);
void InitPhysics();
void InitMenu();
void TextRendering();
void Cleanup();
void Draw();
void Update(float time_delta);
void UpdateMainMenuScene(float time_delta);
void GameLoop();
void PlayDemoFrame(int frame);
void ShowMessage(const string& text, float seconds = 3.0f);
render::RenderSettings CurrentRenderSettings();
void ApplyGraphicsSettings();
bool PauseGame();
void PauseUnattendedGame();
void ResumeGame();
void RestartGame();
void PlaySounds(const vector<SceneEvent>& events);
void UpdateMusic();
bool LoadProgress(SaveFile& file);
void SaveProgress();
void UpdateHud();
void OnMenuAction(ui::MenuAction action);
void KeyCallback(GLFWwindow* window, int key, int scancode, int action,
                 int mods);
void HandleFKey(int key);
void FramebufferSizeCallback(GLFWwindow* window, int width, int height);
void WindowFocusCallback(GLFWwindow* window, int focused);
void JoystickCallback(int joystick, int event);
void HandleGamepad();

// vars
// in the working directory, like the assets
const char* const kSettingsFile = "settings.cfg";
// What the bear found and achieved, deleting it starts all over
const char* const kProgressFile = "progress.cfg";
Settings settings;
unsigned int window_width = 800;  // Size of the framebuffer in pixels
unsigned int window_height = 600;
GLFWwindow* window;
float time_delta;  // Last frame time
// Longer frames (e.g. while the window is dragged) slow the game down instead
// of simulating a few huge steps
const float kMaxTimeStep = 0.1f;

// Demo (--demo) and recording (--record): the game runs with a fixed time step
// and the default settings, so that a script always plays the same way (e.g.
// tools/readme_demo.txt for the GIF of the README)
float fixed_time_step =
    0;  // 0: the time step is the duration of the last frame
bool use_saved_settings = true;
bool recording = false;  //--record
// --opening: the demo or recording begins like a new game, not at the race
// track
bool opening = false;
unique_ptr<DemoScript> demo_script;
unique_ptr<FrameRecorder> recorder;
bool recording_failed = false;

enum GameState { kMainMenu, kPlaying, kPaused };
GameState game_state = kMainMenu;
unique_ptr<ui::Menu> menu;
// Keyboard, mouse and gamepad of the player
unique_ptr<input::Input> controls;

unique_ptr<Shader> main_shader;

unique_ptr<Scene> game_scene;
// The music and the sounds (not while recording: the game runs faster or slower
// than real time then)
unique_ptr<audio::MusicPlayer> music;
audio::MusicDirector music_director;
// The voices of the animals never repeat a sound right away
audio::VariantPicker beaver_voice(audio::SoundEffect::kBeaver);
audio::VariantPicker bear_voice(audio::SoundEffect::kBear);  // Mishka
audio::VariantPicker raccoon_voice(audio::SoundEffect::kRaccoon);
audio::VariantPicker dolphin_voice(audio::SoundEffect::kDolphin);
audio::VariantPicker step_sound(audio::SoundEffect::kStep);
audio::VariantPicker stroke_sound(audio::SoundEffect::kStroke);
// Shadow maps, HDR image, bloom, sun shafts, auto exposure, color grading
unique_ptr<render::Renderer> renderer;

#ifdef _WIN32
// Ask laptops with switchable graphics to run the game on the dedicated
// Nvidia/AMD GPU
extern "C" {
// The drivers look for these names
__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;  // NOLINT
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;    // NOLINT
}
#endif
// The debug information and the messages
unique_ptr<render::TextRenderer> text_renderer;
// What the quests show in this frame
ui::Hud hud;
// The camera swings slowly around the bear behind the main menu
float main_menu_time = 0;
bool recenter_camera = false;  // back behind the bear when the game starts
string last_message = "";
float message_time_left = 0;

int main(int argc, char** argv) {
  // Options anywhere on the command line: --demo <script> plays the input of
  // the script, --record <file> writes every frame to the file (raw video, see
  // FrameRecorder), --fps <frames per second> of both (default 15). They begin
  // at the race track, with --opening like a new game.
  vector<string> arguments;  // width height [fullscreen]
  string demo_path;
  string record_path;
  int fps = 15;
  for (int i = 1; i < argc; ++i) {
    string argument = argv[i];
    bool has_value = i + 1 < argc;
    if (argument == "--demo" && has_value) {
      demo_path = argv[++i];
    } else if (argument == "--record" && has_value) {
      record_path = argv[++i];
    } else if (argument == "--opening") {
      opening = true;
    } else if (argument == "--fps" && has_value) {
      if ((stringstream(argv[++i]) >> fps).fail() || fps <= 0 || fps > 1000) {
        util::FatalError("--fps needs the number of frames per second");
      }
    } else if (argument.starts_with("--")) {
      util::FatalError(
          "Unknown option " + argument +
          " (BIBO [--demo <script>] [--record <file>] [--fps "
          "<frames per second>] [--opening] [width height [fullscreen]])");
    } else {
      arguments.push_back(argument);
    }
  }

  recording = !record_path.empty();
  if (!demo_path.empty() || recording) {
    fixed_time_step = 1.0f / fps;
    use_saved_settings = false;
  }
  if (!demo_path.empty()) {
    demo_script = make_unique<DemoScript>();
    string error;
    if (!demo_script->Load(demo_path, fps, error)) {
      util::FatalError("Demo script " + demo_path + ": " + error);
    }
  }

  // Saved by the settings menu, the command line arguments take precedence
  if (use_saved_settings) {
    settings.Load(kSettingsFile);
  }

  if (arguments.size() >= 2) {
    cout << "You are running" << endl;
    if ((stringstream(arguments[0]) >> settings.width).fail() ||
        settings.width <= 0) {
      util::FatalError("Could not parse first element, try again!");
    }
    if ((stringstream(arguments[1]) >> settings.height).fail() ||
        settings.height <= 0) {
      util::FatalError("Could not parse second element, try again!");
    }
    if (arguments.size() >= 3) {
      bool fullscreen;
      if ((stringstream(arguments[2]) >> fullscreen).fail()) {
        util::FatalError("Could not parse third command-line-arg, try again!");
      }
      settings.window_mode = fullscreen ? kFullscreen : kWindowed;
    }
  }

  cout << "Starting BIBO game" << endl;

  Initialize();

  if (!record_path.empty()) {
    recorder =
        make_unique<FrameRecorder>(record_path, window_width, window_height);
    if (!recorder->IsOpen()) {
      util::FatalError("Could not create " + record_path);
    }
    cout << "Recording " << window_width << "x" << window_height
         << " pixels at " << fps << " fps to " << record_path << endl;
  }

  GameLoop();

  if (recorder) {
    cout << "Recorded " << recorder->GetFrameCount() << " frames" << endl;
    recorder.reset();
  }

  Cleanup();

  glfwDestroyWindow(window);

  glfwTerminate();

  return recording_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

void Initialize() {
  if (!glfwInit()) {
    util::FatalError("Could not init glfw.");
  }

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
#ifndef NDEBUG
  // For render::EnableDebugOutput
  glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GL_TRUE);
#endif
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

  // Windowed, full screen or borderless (see settings)
  window = display::CreateWindow(settings.window_mode, settings.width,
                                 settings.height, "BIBO Project");

  if (!window) {
    glfwTerminate();
    util::FatalError(
        "Could not create a window with an OpenGL 4.3 core context");
  }
  display::SetWindowIcon(window, "Icon/bibo.png");
  // The framebuffer can be smaller than requested (e.g. limited to the screen)
  // or larger (scaled on high DPI screens)
  int framebuffer_width, framebuffer_height;
  glfwGetFramebufferSize(window, &framebuffer_width, &framebuffer_height);
  window_width = std::max(framebuffer_width, 1);
  window_height = std::max(framebuffer_height, 1);

  // Input goes to the game or, while it is visible, to the menu
  glfwSetKeyCallback(window, KeyCallback);
  glfwSetCharCallback(window, [](GLFWwindow*, unsigned int codepoint) {
    if (menu && menu->IsVisible()) menu->OnChar(codepoint);
  });
  glfwSetMouseButtonCallback(window,
                             [](GLFWwindow*, int button, int action, int mods) {
                               if (menu && menu->IsVisible())
                                 menu->OnMouseButton(button, action, mods);
                             });
  glfwSetScrollCallback(window, [](GLFWwindow*, double, double y_offset) {
    if (menu && menu->IsVisible()) menu->OnScroll(y_offset);
    // zooms the camera
    else if (controls)
      controls->OnScroll(y_offset);
  });
  // The menu always knows where the mouse is, so that it highlights the right
  // button as soon as it opens. During the game the mouse is captured and turns
  // the camera.
  glfwSetCursorPosCallback(window, [](GLFWwindow*, double x, double y) {
    if (menu) menu->OnCursorPos(x, y);
    if (controls) controls->OnCursorPos(x, y);
  });
  glfwSetJoystickCallback(JoystickCallback);
  glfwSetCursorEnterCallback(window, [](GLFWwindow*, int entered) {
    if (menu) menu->OnCursorEnter(entered == GLFW_TRUE);
  });
  glfwSetFramebufferSizeCallback(window, FramebufferSizeCallback);
  glfwSetWindowFocusCallback(window, WindowFocusCallback);
  glfwMakeContextCurrent(window);

  // GLEW initialization
  glewExperimental = true;  // Important for loading in old OSes
  GLenum error = glGetError();
  if (error != GL_NO_ERROR) {
    cerr << "OpenGL Error: " << error << endl;
  }
  GLenum glew_status = glewInit();
#ifdef GLEW_ERROR_NO_GLX_DISPLAY
  // On Wayland there is no GLX display, but the OpenGL functions were loaded
  // nevertheless
  if (glew_status == GLEW_ERROR_NO_GLX_DISPLAY) {
    glew_status = GLEW_OK;
  }
#endif
  if (glew_status != GLEW_OK) {
    glfwTerminate();
    util::FatalError(
        string("Could not load glew: ") +
        reinterpret_cast<const char*>(glewGetErrorString(glew_status)));
  }
  if (glewIsSupported("GL_VERSION_4_3")) {
    cout << "GLEW: OpenGL Version 4.3 is supported!" << endl;
  } else {
    cerr << "GLEW: OpenGL Version is below 4.3! :(" << endl;
  }

#ifndef NDEBUG
  render::EnableDebugOutput();
#endif

  InitPhysics();

  Init(window);
}

void InitShaders() {
  cout << "Initializing shaders..." << endl;
  // Objects of the track (the world, the bear and the post processing have
  // their own shaders)
  cout << "Main shader..." << endl;
  main_shader =
      make_unique<Shader>("Shader/main_shader.vert", "Shader/main_shader.frag");
  cout << "Text renderer (FreeType)..." << endl;
  text_renderer = make_unique<render::TextRenderer>();
  text_renderer->Resize(window_width, window_height);

  main_shader->Enable();
  main_shader->Set("colorTextureSampler", render::texture_unit::kColor);
  main_shader->Set("normalMap", render::texture_unit::kNormalMap);

  cout << "Renderer (shadow maps, HDR, bloom)..." << endl;
  renderer = make_unique<render::Renderer>(window_width, window_height);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
}

void Init(GLFWwindow* window) {
  glEnable(GL_DEPTH_TEST);
  controls = make_unique<input::Input>(window);

  InitShaders();

  cout << "Loading assets from files via assimp and setting up scene..."
       << endl;
  if (!recording) {
    // The music of the main menu begins while the scene loads
    music = make_unique<audio::MusicPlayer>(settings.music);
  }
  SaveFile progress;
  const bool has_progress = LoadProgress(progress);
  SceneStart start;
  if (use_saved_settings) {
    start = SceneStart::Load(progress);
  } else if (opening) {
    start.kind = SceneStart::Kind::kOpening;
  }
  game_scene =
      make_unique<Scene>(window, main_shader.get(), physics_world.get(), start);
  game_scene->SetViewportSize(window_width, window_height);
  if (has_progress) {
    game_scene->GetAdventure().Load(progress);
  }
  game_scene->SetPlaying(false);
  // Simulating the first second (without input) lets the bear land on the
  // ground and the camera follow it before the main menu shows them
  for (int i = 0; i < 60; ++i) {
    game_scene->Update(1.0f / 60.0f);
  }

  ApplyGraphicsSettings();
  InitMenu();
}

void InitMenu() {
  cout << "Initializing menus (RmlUi)..." << endl;
  menu = make_unique<ui::Menu>(window, settings, OnMenuAction);
  menu->ShowMainMenu();
  if (!menu->IsVisible()) {
    // Without menus (e.g. missing UI folder) the game starts right away, ESC
    // quits as in earlier versions
    game_state = kPlaying;
  }
}

// Applies the settings that are not read directly when drawing (like
// settings.hdr)
void ApplyGraphicsSettings() {
  glfwSwapInterval(settings.vsync ? 1 : 0);
  glPolygonMode(GL_FRONT_AND_BACK, settings.wireframe ? GL_LINE : GL_FILL);
  tex_settings::bilinear = settings.bilinear_filtering;
  tex_settings::mip_mapping_quality = settings.mipmapping;
  game_scene->GetWorld().SetDetail(settings.world_detail);
  if (music) {
    music->SetEnabled(settings.music);
    music->SetEffectsEnabled(settings.sound_effects);
  }
}

void OnMenuAction(ui::MenuAction action) {
  switch (action) {
    case ui::MenuAction::kStart:
      recenter_camera = true;
      [[fallthrough]];
    case ui::MenuAction::kResume:
      ResumeGame();
      break;
    case ui::MenuAction::kQuit:
      glfwSetWindowShouldClose(window, true);
      break;
    case ui::MenuAction::kRestart:
      RestartGame();
      break;
    case ui::MenuAction::kMainMenu:
      SaveProgress();
      // Start in the main menu begins a new run
      game_scene->Restart();
      game_state = kMainMenu;
      main_menu_time = 0;
      menu->ShowMainMenu();
      break;
    case ui::MenuAction::kGraphicsChanged:
      ApplyGraphicsSettings();
      break;
    case ui::MenuAction::kApplyDisplay:
      // The new framebuffer size arrives in FramebufferSizeCallback
      display::ApplyWindowMode(window, settings.window_mode, settings.width,
                               settings.height);
      // the swap interval (VSync) may be reset by a new video mode
      ApplyGraphicsSettings();
      [[fallthrough]];
    case ui::MenuAction::kSettingsClosed:
      if (use_saved_settings && !settings.Save(kSettingsFile)) {
        cerr << "WARNING: Could not save the settings to " << kSettingsFile
             << endl;
      }
      break;
  }
}

/**
 * @return false if there is no pause menu (e.g. missing UI folder), the game
 * keeps running then
 */
bool PauseGame() {
  menu->ShowPauseMenu();
  if (!menu->IsVisible()) {
    return false;
  }
  game_state = kPaused;
  return true;
}

void ResumeGame() {
  game_state = kPlaying;
  menu->Hide();
  // The button that pressed Start or Resume in the menu is not meant for the
  // game: it may be the jump button, or the one that answers a conversation
  controls->IgnoreMenuPress();
}

void RestartGame() {
  game_scene->Restart();
  ResumeGame();
}

void FramebufferSizeCallback(GLFWwindow* window, int width, int height) {
  if (width <= 0 || height <= 0) {
    return;  // minimized
  }
  window_width = width;
  window_height = height;
  if (game_scene) {
    // The render targets have the size of the window
    renderer->Resize(width, height);
    text_renderer->Resize(width, height);
    game_scene->SetViewportSize(width, height);
  }
  if (menu) {
    menu->OnFramebufferResized(width, height);
  }
  if (settings.window_mode == kWindowed && !glfwGetWindowMonitor(window)) {
    // Keeps the size of a window resized by the user (e.g. by dragging its
    // border) for the settings
    glfwGetWindowSize(window, &settings.width, &settings.height);
  }
}

/**
 * Pauses the game when the player cannot control it any more. Without menus it
 * keeps running, and a demo needs neither the keyboard nor a gamepad.
 */
void PauseUnattendedGame() {
  if (game_state == kPlaying && menu && !demo_script) {
    PauseGame();
  }
}

void WindowFocusCallback(GLFWwindow* window, int focused) {
  // e.g. when switching to another window with Alt+Tab
  if (!focused) {
    PauseUnattendedGame();
  }
}

void KeyCallback(GLFWwindow* window, int key, int scancode, int action,
                 int mods) {
  if (!menu) {
    return;  // still loading
  }
  if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
    switch (game_state) {
      case kPlaying:
        if (!PauseGame()) {
          // without menus ESC quits as in earlier versions
          glfwSetWindowShouldClose(window, true);
        }
        break;
      case kPaused:
        if (!menu->Back()) {
          ResumeGame();
        }
        break;
      case kMainMenu:
        menu->Back();
        break;
    }
    return;
  }
  if (game_state == kPlaying && key == GLFW_KEY_R && action == GLFW_PRESS) {
    RestartGame();  // once per press
    return;
  }

  if (game_state == kPlaying) {
    if (action == GLFW_PRESS) {
      HandleFKey(key);
    }
  } else {
    menu->OnKey(key, action, mods);
  }
}

void GameLoop() {
  auto time = glfwGetTime();
  int frame = 0;
  // Every frame advances the game by the same time: a recording as fast as the
  // frames can be drawn, a demo in real time
  unique_ptr<FramePacer> pacer;
  if (fixed_time_step > 0 && !recorder) {
    pacer = make_unique<FramePacer>(fixed_time_step);
  }
  while (!glfwWindowShouldClose(window)) {
    if (pacer) {
      pacer->WaitForFrame();
    }
    auto time_new = glfwGetTime();
    if (fixed_time_step > 0) {
      time_delta = fixed_time_step;
    } else {
      time_delta = static_cast<float>(time_new - time);
    }
    time = time_new;

    glfwPollEvents();

    // Nothing to draw while the window is minimized
    if (glfwGetWindowAttrib(window, GLFW_ICONIFIED)) {
      glfwWaitEvents();
      continue;
    }

    if (demo_script) {
      PlayDemoFrame(frame);
    }
    ++frame;

    controls->Update();
    HandleGamepad();
    // Handles the buttons pressed in the menu (e.g. Start changes the game
    // state)
    menu->Update();
    // The mouse turns the camera during the game and is a normal cursor in the
    // menus
    controls->SetMouseCaptured(game_state == kPlaying &&
                               glfwGetWindowAttrib(window, GLFW_FOCUSED));

    message_time_left = std::max(0.0f, message_time_left - time_delta);

    // Do game logic here, the game stands still while it is paused
    if (game_state == kMainMenu) {
      main_shader->Enable();
      UpdateMainMenuScene(std::min(time_delta, kMaxTimeStep));
    } else if (game_state == kPlaying) {
      main_shader->Enable();
      Update(std::min(time_delta, kMaxTimeStep));
      vector<SceneEvent> events = game_scene->TakeEvents();
      for (const SceneEvent& event : events) {
        if (event == SceneEvent(SalmonQuest::Event::kEaten)) {
          ShowMessage("A salmon for Mishka's quest! +" +
                      to_string(SalmonQuest::kSalmonPoints) + " points (" +
                      to_string(game_scene->GetSalmonEaten()) + "/" +
                      to_string(game_scene->GetPoolCount()) + ")");
        } else if (event == SceneEvent(StonesQuest::Event::kArrived)) {
          ShowMessage(
              "You found the stone circle! Inspect the flat stone in the "
              "middle.",
              4.0f);
        } else if (event == SceneEvent(StonesQuest::Event::kInspected)) {
          ShowMessage(string("Go back and tell ") + StonesQuest::kSpeaker +
                          " what is happening at the stones.",
                      4.0f);
        }
      }
      PlaySounds(events);
      if (game_scene->GetAdventure().TakeUnsaved()) {
        SaveProgress();
      }
    }
    UpdateMusic();
    UpdateHud();
    // Do drawing of game here
    Draw();

    // The HUD of the quests and the menus
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);  // also in wireframe mode
    menu->Render();
    glPolygonMode(GL_FRONT_AND_BACK, settings.wireframe ? GL_LINE : GL_FILL);

    if (recorder && !recording_failed &&
        !recorder->RecordFrame(window_width, window_height)) {
      cerr << "ERROR: Could not record the frame (the disk is full or the "
              "window size changed)"
           << endl;
      recording_failed = true;
      glfwSetWindowShouldClose(window, true);
    }

    glfwSwapBuffers(window);
  }

  SaveProgress();
  // The window was closed: saves the settings if their menu was still open
  menu->Hide();
  menu->Update();
}

// The keys of the demo script are pressed as on the keyboard, for the menus and
// the game
void PlayDemoFrame(int frame) {
  for (const DemoScript::Event& event : demo_script->EventsAt(frame)) {
    switch (event.type) {
      case DemoScript::Event::kKeyDown:
      case DemoScript::Event::kKeyUp: {
        bool down = event.type == DemoScript::Event::kKeyDown;
        input::SetScriptedKey(event.key, down);
        KeyCallback(window, event.key, glfwGetKeyScancode(event.key),
                    down ? GLFW_PRESS : GLFW_RELEASE, 0);
        break;
      }
      case DemoScript::Event::kQuit:
        glfwSetWindowShouldClose(window, true);
        break;
    }
  }
}

void Update(float time_delta) {
  // WASD moves the free camera (L) instead of the bear
  input::PlayerInput player = controls->ReadPlayerInput(
      time_delta, settings, !game_scene->IsCameraLocked());
  player.recenter = player.recenter || recenter_camera;
  recenter_camera = false;
  game_scene->SetPlaying(true);
  game_scene->Update(time_delta, player);
}

/**
 * The island lives behind the main menu: the bear sleeps in its den before a
 * new game and rests where the last one was saved, the animals go on with what
 * they do and the camera swings slowly to both sides. Only the time of the
 * day stands still, so that the game begins before the sunrise and
 * goes on when it was saved.
 */
void UpdateMainMenuScene(float time_delta) {
  const float angle = 0.4f, rate = 0.15f;  // radians, radians per second
  input::PlayerInput player;
  float before = std::sin(main_menu_time * rate);
  main_menu_time += time_delta;
  player.look.x = angle * (std::sin(main_menu_time * rate) - before);
  game_scene->SetPlaying(false);
  game_scene->LockCamera();  // L and WASD fly the camera only during the game
  game_scene->Update(time_delta, player);
  game_scene->LockCamera();
  game_scene->TakeEvents();  // no messages and sounds before the game starts
}

// The sound of something that happened on the opening quest (Pip and Mo
// chitter, see PlaySounds)
void PlaySound(OpeningQuest::Event event) {
  switch (event) {
    case OpeningQuest::Event::kSunrise:
      music->Play(audio::SoundEffect::kPerk, 0, 0.6f);
      break;
    case OpeningQuest::Event::kBayReached:
      music->Play(audio::SoundEffect::kWhale, 0, 0.5f);
      break;
    case OpeningQuest::Event::kWhaleAfloat:
      music->Play(audio::SoundEffect::kSplash);
      music->Play(audio::SoundEffect::kStarFound);
      break;
    case OpeningQuest::Event::kCompleted:
      music->Play(audio::SoundEffect::kSuccess);
      break;
    default:
      break;
  }
}

// ... on the race
void PlaySound(RaceQuest::Event event) {
  switch (event) {
    case RaceQuest::Event::kBeaverSound:
      // The beaver chatters while its words appear (it does not speak), never
      // the same sound twice in a row
      music->Play(audio::SoundEffect::kBeaver, beaver_voice.Next(), 0.85f);
      break;
    case RaceQuest::Event::kCountdownTick:
      music->Play(audio::SoundEffect::kCountdown);
      break;
    case RaceQuest::Event::kStart:
      music->Play(audio::SoundEffect::kGo);
      break;
    case RaceQuest::Event::kCheckpoint:
      music->Play(audio::SoundEffect::kCheckpoint, 0, 0.7f);
      break;
    case RaceQuest::Event::kCompleted:
      music->Play(audio::SoundEffect::kSuccess);
      break;
    case RaceQuest::Event::kFailed:
      music->Play(audio::SoundEffect::kFailure);
      break;
    default:
      break;
  }
}

// ... while fishing for Mishka
void PlaySound(SalmonQuest::Event event) {
  switch (event) {
    case SalmonQuest::Event::kBearSound:
      // Mishka grumbles while its words appear, never the same sound twice in
      // a row
      music->Play(audio::SoundEffect::kBear, bear_voice.Next(), 0.9f);
      break;
    case SalmonQuest::Event::kEaten:
      music->Play(audio::SoundEffect::kCheckpoint, 0, 0.7f);
      break;
    case SalmonQuest::Event::kCompleted:
      music->Play(audio::SoundEffect::kSuccess);
      break;
    default:
      break;
  }
}

// ... on the quest of the standing stones (Chonk chitters, see PlaySounds)
void PlaySound(StonesQuest::Event event) {
  switch (event) {
    case StonesQuest::Event::kArrived:
      music->Play(audio::SoundEffect::kCheckpoint, 0, 0.7f);
      break;
    case StonesQuest::Event::kCompleted:
      music->Play(audio::SoundEffect::kSuccess);
      break;
    default:
      break;
  }
}

// ... on the adventures of the bear outside of the quests
void PlaySound(const Happening& happening) {
  using Type = Happening::Type;
  using audio::SoundEffect;
  switch (happening.type) {
    case Type::kStep:
      music->Play(SoundEffect::kStep, step_sound.Next(),
                  0.5f * happening.strength);
      break;
    case Type::kJump:
      music->Play(SoundEffect::kJump, 0, 0.5f);
      break;
    case Type::kLanding:
      music->Play(SoundEffect::kLanding, 0, 0.9f * happening.strength);
      break;
    case Type::kStroke:
      music->Play(SoundEffect::kStroke, stroke_sound.Next(), 0.6f);
      break;
    case Type::kKnockedOver:
      music->Play(SoundEffect::kBonk);
      break;
    case Type::kHoneycomb: {
      // Up the scale with every one in a row, it stays at the top
      const int last = audio::SoundEffectVariants(SoundEffect::kHoney) - 1;
      music->Play(SoundEffect::kHoney, std::min(happening.index, last));
      break;
    }
    case Type::kPerk:
      music->Play(SoundEffect::kPerk);
      break;
    case Type::kLetter:
      music->Play(SoundEffect::kLetter);
      break;
    case Type::kChestLocked:
      music->Play(SoundEffect::kLocked);
      break;
    case Type::kChestOpened:
      music->Play(SoundEffect::kChest);
      break;
    case Type::kStarFalls:
      music->Play(SoundEffect::kStarFalls);
      break;
    case Type::kStarLands:
      music->Play(SoundEffect::kStarLands);
      break;
    case Type::kStarFound:
      music->Play(SoundEffect::kStarFound);
      break;
    case Type::kFireflies:
      music->Play(SoundEffect::kFireflies);
      break;
    case Type::kWhale:
      music->Play(SoundEffect::kWhale);
      break;
    case Type::kDolphins:
      music->Play(SoundEffect::kDolphin, dolphin_voice.Next());
      break;
    case Type::kAchievement:
      music->Play(SoundEffect::kAchievement);
      break;
  }
}

// The sounds of what happened in the scene
void PlaySounds(const vector<SceneEvent>& events) {
  if (!music) {
    return;
  }
  int chatters = 0;
  bool splash = false;
  for (const SceneEvent& event : events) {
    if (const OpeningQuest::Event* morning =
            std::get_if<OpeningQuest::Event>(&event)) {
      PlaySound(*morning);
    } else if (const RaceQuest::Event* race =
                   std::get_if<RaceQuest::Event>(&event)) {
      PlaySound(*race);
    } else if (const SalmonQuest::Event* salmon =
                   std::get_if<SalmonQuest::Event>(&event)) {
      PlaySound(*salmon);
    } else if (const StonesQuest::Event* stones =
                   std::get_if<StonesQuest::Event>(&event)) {
      PlaySound(*stones);
    } else if (const Happening* happening = std::get_if<Happening>(&event)) {
      PlaySound(*happening);
    } else if (std::get<AnimalEvent>(event) == AnimalEvent::kSplash) {
      splash = true;
    } else {
      ++chatters;
    }
  }
  // Pip, Mo and Chonk chitter while their words appear, the raccoons that cheer
  // when they hop
  for (int i = 0; i < std::min(chatters, 2); ++i) {
    music->Play(audio::SoundEffect::kRaccoon, raccoon_voice.Next(), 0.7f);
  }
  if (splash) {
    music->Play(audio::SoundEffect::kSplash, 0, 0.8f);
  }
}

/**
 * The music that suits what the game does
 */
void UpdateMusic() {
  if (!music) {
    return;
  }
  const OpeningQuest::Stage morning = game_scene->GetOpeningQuest().GetStage();
  const RaceQuest::Stage race = game_scene->GetRaceQuest().GetStage();
  const vec3 to_stones =
      game_scene->GetActors().GetStoneCircle().GetPosition() -
      game_scene->GetBear().GetPosition();
  music_director.Update(
      time_delta,
      {.main_menu = game_state == kMainMenu,
       .paused = game_state == kPaused,
       .talking = game_scene->GetQuests().IsInConversation(),
       .dawn = morning == OpeningQuest::Stage::kSleeping ||
               morning == OpeningQuest::Stage::kWaking ||
               morning == OpeningQuest::Stage::kFollowing,
       .racing = race != RaceQuest::Stage::kIdle &&
                 race != RaceQuest::Stage::kTalking,
       .fishing = game_scene->GetSalmonQuest().IsActive(),
       .in_water = game_scene->IsBearInWater(),
       .stones_distance = glm::length(vec2(to_stones.x, to_stones.z))});
  music->SetMusic(music_director.GetTrack(), music_director.GetLevel());
}

/**
 * The demos and the recordings neither read nor change the progress of the
 * player
 * @return false if there is none
 */
bool LoadProgress(SaveFile& file) {
  return use_saved_settings && file.Load(kProgressFile);
}

void SaveProgress() {
  if (!use_saved_settings) {
    return;
  }
  SaveFile file;
  game_scene->GetAdventure().Save(file);
  // Where the next game goes on (only when the opening quest is completed)
  game_scene->GetRestPlace().Save(file);
  if (!file.Save(kProgressFile)) {
    cerr << "WARNING: The progress was not saved to " << kProgressFile << endl;
  }
}

/**
 * What the quests show, on the HUD of the menu or (without it) as plain text
 */
void UpdateHud() {
  const StonesQuest& stones = game_scene->GetStonesQuest();
  const Adventure& adventure = game_scene->GetAdventure();
  const std::optional<Adventure::Goal> found = adventure.GetGoal();
  const vec2 opening_goal = game_scene->GetActors().GetOpeningCast().GetGoal();
  const vec3 goal =
      game_scene->GetOpeningQuest().IsActive()
          ? vec3(opening_goal.x, 0.0f, opening_goal.y)
      : found ? found->position
      : stones.GetStage() == StonesQuest::Stage::kReturning
          ? game_scene->GetActors().GetChonk().GetPosition()
          : game_scene->GetActors().GetStoneCircle().GetPosition();
  hud = ui::BuildHud({.race = game_scene->GetRaceQuest(),
                      .fishing = game_scene->GetSalmonQuest(),
                      .stones = stones,
                      .dialog = game_scene->GetQuests().GetShownDialog(),
                      .prompt = game_scene->GetQuests().GetTalkPrompt(),
                      .way_to_goal = goal - game_scene->GetBear().GetPosition(),
                      .camera_forward = game_scene->GetCamera().GetForward(),
                      .gamepad = controls->HasGamepad(),
                      .honeycombs = &adventure.GetHoneycombs(),
                      .sea = &adventure.GetSea(),
                      .notice = adventure.GetNotice(),
                      .pop = adventure.GetPop().time_left > 0.0f
                                 ? adventure.GetPop().text
                                 : "",
                      .goal = found ? found->text : "",
                      .goal_time = found ? found->time_left : 0.0f,
                      .opening = &game_scene->GetOpeningQuest()});
  hud.visible = game_state != kMainMenu;
  menu->SetHud(hud);
  menu->SetHelpVisible(settings.show_help && game_state == kPlaying);
}

/**
 * A line at the bottom of the window for a while
 */
void ShowMessage(const string& text, float seconds) {
  last_message = text;
  message_time_left = seconds;
}

/**
 * Start (Options on a DualSense) pauses and resumes the game, the D-pad (or
 * left stick), A (Cross) and B (Circle) work the menus like the arrow keys,
 * ENTER and ESC
 */
void HandleGamepad() {
  if (!controls->HasGamepad()) {
    return;
  }
  if (game_state == kPlaying) {
    if (controls->WasPressed(GLFW_GAMEPAD_BUTTON_START)) {
      PauseGame();
    }
    return;
  }
  if (game_state == kPaused &&
      controls->WasPressed(GLFW_GAMEPAD_BUTTON_START)) {
    ResumeGame();
    return;
  }
  for (int key : controls->GetMenuKeys()) {
    KeyCallback(window, key, 0, GLFW_PRESS, 0);
    KeyCallback(window, key, 0, GLFW_RELEASE, 0);
  }
}

void JoystickCallback(int joystick, int event) {
  if (event == GLFW_CONNECTED) {
    const char* joystick_name = glfwGetJoystickName(joystick);
    const string name = joystick_name ? joystick_name : "";
    ShowMessage(glfwJoystickIsGamepad(joystick)
                    ? "Gamepad connected: " + name
                    : "Controller without a gamepad mapping: " + name +
                          " (add it to " + input::Input::kMappingsFile + ")",
                4.0f);
  } else if (event == GLFW_DISCONNECTED) {
    ShowMessage("Gamepad disconnected", 4.0f);
    PauseUnattendedGame();  // e.g. the battery is empty
  }
}

render::RenderSettings CurrentRenderSettings() {
  render::RenderSettings result;
  result.hdr = settings.hdr;
  result.bloom = settings.bloom;
  result.shadows = settings.shadows;
  result.normal_mapping = settings.normal_mapping;
  result.transparency = settings.transparency;
  result.ground_fog = settings.ground_fog;
  result.wireframe = settings.wireframe;
  return result;
}

void Draw() {
  // Shadow maps, the scene in HDR, exposure, bloom, sun shafts and grading
  // (render::Renderer)
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  renderer->Render(game_scene->GetRenderer(), CurrentRenderSettings(),
                   time_delta);
  // The HUD on top of the final image
  glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
  TextRendering();
  glPolygonMode(GL_FRONT_AND_BACK, settings.wireframe ? GL_LINE : GL_FILL);
  glBindTexture(GL_TEXTURE_2D, 0);
}

void Cleanup() {
  cout << "Cleaning up memory..." << endl;
  // Releases the OpenGL resources of the menus, so it must happen before the
  // window (and its context) is destroyed
  menu.reset();
  music.reset();
  game_scene.reset();
  renderer.reset();
  text_renderer.reset();
  main_shader.reset();
  // The scene (and the character controller of the bear) must be released
  // before the physics world
  physics_world.reset();
}

void InitPhysics() {
  cout << "Initializing Jolt Physics..." << endl;
  physics_world = make_unique<physics::PhysicsWorld>();
}

/**
 * @param position Where the line begins, in parts of the window from the bottom
 * left corner
 */
void DrawText(const string& text, vec2 position, float scale, vec3 color) {
  text_renderer->Draw(text, position * vec2(window_width, window_height), scale,
                      color);
}

/**
 * The quests without the HUD document (e.g. missing UI folder)
 */
void DrawPlainHud() {
  const vec3 color(0.95f, 0.85f, 0.4f);
  if (!hud.speaker.empty()) {
    DrawText(hud.speaker + ": " + hud.text, vec2(0.1f, 0.3f), 0.4f, color);
    string choices;
    for (std::size_t i = 0; i < hud.choices.size(); ++i) {
      bool selected = static_cast<int>(i) == hud.selected_choice;
      choices +=
          (selected ? "[" : " ") + hud.choices[i] + (selected ? "]  " : "   ");
    }
    DrawText(choices, vec2(0.1f, 0.25f), 0.45f, color);
  } else if (!hud.prompt.empty()) {
    DrawText(hud.prompt_key + ": " + hud.prompt, vec2(0.1f, 0.3f), 0.45f,
             color);
  }
  const vec2 progress(0.1f, 0.2f);  // only one quest is on at a time
  DrawText(hud.objective, progress, 0.5f, color);
  if (hud.fishing) {
    DrawText(hud.fishing_time + "   Salmon: " + hud.salmon +
                 "   Score: " + hud.score,
             progress, 0.5f, color);
  }
  if (hud.racing) {
    DrawText(hud.race_time + "   Checkpoints: " + hud.checkpoints, progress,
             0.5f, color);
  }
  DrawText(hud.countdown, vec2(0.5f), 1.5f, color);
  if (!hud.honey.empty()) {
    DrawText("Honeycombs: " + hud.honey +
                 (hud.letters.empty() ? "" : "   Letters: " + hud.letters),
             vec2(0.1f, 0.15f), 0.4f, color);
  }
  if (!hud.notice_title.empty()) {
    DrawText(hud.notice_title + ": " + hud.notice_text, vec2(0.1f, 0.7f), 0.35f,
             color);
  }
}

void TextRendering() {
  if (game_state == kMainMenu) {
    return;  // the main menu covers the HUD
  }
  if (settings.show_help && !menu->HasHelp()) {
    float y = 0.75f;  // below the debug information
    for (const ui::HelpLine& line : ui::GetHelp()) {
      DrawText(line.keys + (line.gamepad.empty() ? "" : " or " + line.gamepad) +
                   ": " + line.action,
               vec2(0.1f, y), 0.5f, vec3(0.95f, 0.85f, 0.4f));
      y -= 0.06f;
    }
  }
  if (settings.show_debug_info) {
    const vec3 color(0.9f, 0.5f, 0.5f);
    DrawText("FPS: " + to_string(1.f / time_delta).substr(0, 4),
             vec2(0.1f, 0.9f), 0.6f, color);
    DrawText("Frametime: " + to_string(time_delta).substr(0, 5),
             vec2(1.0f / 3.0f, 0.9f), 0.6f, color);
    // Fewer objects are drawn with view frustum culling (F8)
    const SceneRenderer& scene_renderer = game_scene->GetRenderer();
    string drawn_objects = to_string(scene_renderer.GetDrawnGeometryCount()) +
                           "/" + to_string(scene_renderer.GetGeometryCount());
    DrawText("Objects: " + drawn_objects, vec2(0.62f, 0.9f), 0.6f, color);
    // The streamed world: chunks drawn and loaded (per level of detail), drawn
    // plants and stones, jobs of the worker threads
    world::World::Statistics world = game_scene->GetWorld().GetStatistics();
    // The animals with fur: drawn and moved (only the ones that are seen)
    const SceneRenderer::AnimalStatistics& animals =
        scene_renderer.GetAnimalStatistics();
    string lods;
    for (int count : world.streaming.chunks_at_lod) {
      lods += (lods.empty() ? "" : "/") + to_string(count);
    }
    DrawText("Chunks: " + to_string(world.drawn_chunks) + " drawn (LOD " +
                 lods + ")  Plants: " + to_string(world.drawn_instances) +
                 "  Jobs: " + to_string(world.streaming.pending_jobs),
             vec2(0.1f, 0.855f), 0.4f, color);
    DrawText("Animals: " + to_string(animals.drawn) + "/" +
                 to_string(animals.animals) + " drawn, " +
                 to_string(animals.moved) + " moved",
             vec2(0.1f, 0.815f), 0.4f, color);
  }

  if (!menu->HasHud()) {
    DrawPlainHud();
  } else if (!hud.speaker.empty()) {
    return;  // the message would be under the conversation box
  }
  if (message_time_left > 0) {
    DrawText(last_message, vec2(0.1f), 0.4f, vec3(0.7f, 0.5f, 0.8f));
  }
}

/**
 * Switches a setting and says so
 */
void Toggle(bool& setting, const string& name) {
  setting = !setting;
  ApplyGraphicsSettings();
  ShowMessage(name + (setting ? " enabled" : " disabled"));
}

// The F-keys change the same settings as the settings menu
void HandleFKey(int key) {
  switch (key) {
    case GLFW_KEY_F1:
      settings.show_help = !settings.show_help;
      break;
    case GLFW_KEY_F2:
      Toggle(settings.show_debug_info, "Debug information");
      break;
    case GLFW_KEY_F3:
      Toggle(settings.wireframe, "Wireframe mode");
      break;
    case GLFW_KEY_F4:
      settings.bilinear_filtering = !settings.bilinear_filtering;
      ApplyGraphicsSettings();
      ShowMessage(string("Texture sampling: ") + (settings.bilinear_filtering
                                                      ? "bilinear"
                                                      : "nearest neighbor"));
      break;
    case GLFW_KEY_F5: {
      const char* const qualities[] = {"off", "nearest neighbor", "linear"};
      settings.mipmapping = (settings.mipmapping + 1) % 3;
      ApplyGraphicsSettings();
      ShowMessage(string("Mipmapping: ") + qualities[settings.mipmapping]);
      break;
    }
    case GLFW_KEY_F6:
      Toggle(settings.normal_mapping, "Normal mapping");
      break;
    case GLFW_KEY_F7:
      Toggle(settings.shadows, "Shadow mapping (PCF)");
      break;
    case GLFW_KEY_F8: {
      SceneRenderer& scene_renderer = game_scene->GetRenderer();
      bool culling = scene_renderer.IsViewFrustumCullingEnabled();
      Toggle(culling, "View frustum culling");
      scene_renderer.SetViewFrustumCullingEnabled(culling);
      break;
    }
    case GLFW_KEY_F9:
      Toggle(settings.transparency, "Transparency");
      break;
    case GLFW_KEY_F10:
      Toggle(settings.hdr, "HDR");
      break;
    case GLFW_KEY_F11:
      if (settings.hdr) {
        Toggle(settings.bloom, "Bloom and sun shafts (requires HDR)");
      }
      break;
    default:
      break;
  }
}
