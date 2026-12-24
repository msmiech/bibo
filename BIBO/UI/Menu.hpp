#ifndef BIBO_UI_MENU_HPP_
#define BIBO_UI_MENU_HPP_
#include <GLFW/glfw3.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "../Util/Settings.hpp"
#include "Hud.hpp"

namespace bibo {
namespace ui {
enum class MenuAction {
  kStart,     // Main menu: start the game
  kResume,    // Pause menu: continue the game
  kQuit,      // Main and pause menu: quit the game
  kRestart,   // Pause menu: start again at the start
  kMainMenu,  // Pause menu: back to the main menu
  // Settings menu: a graphics setting was changed (they are applied
  // immediately)
  kGraphicsChanged,
  kApplyDisplay,  // Settings menu: a new window mode or resolution was applied
  // Settings menu: closed, with Back or ESC, or together with all menus (Hide)
  kSettingsClosed
};

/**
 * A line of the help (F1): what a key or button does
 */
struct HelpLine {
  std::string keys;
  std::string gamepad;  // empty: only on the keyboard or the mouse
  std::string action;
};
const std::vector<HelpLine>& GetHelp();

/**
 * @return Pixels per dp (the unit of the sizes in the style sheets) for a
 * framebuffer: 720 dp are as high as the window, and the panels of the menus
 * also fit into a narrow one
 */
float MenuScale(int width, int height);

/**
 * Main menu, pause menu and settings menu of the game, rendered with RmlUi on
 * top of the scene, and the HUD of the quests (the conversations, the countdown
 * and the time of the race) under the menus. The menus are RML documents with
 * an RCSS style sheet (similar to HTML and CSS) in the UI folder. The settings
 * menu changes the Settings directly and reports the changes with a MenuAction.
 */
class Menu {
 public:
  /**
   * @param on_action Called from Update() when a button was pressed or a
   * setting was changed
   */
  Menu(GLFWwindow* window, Settings& settings,
       std::function<void(MenuAction)> on_action);
  ~Menu();
  Menu(const Menu&) = delete;
  Menu& operator=(const Menu&) = delete;

  void ShowMainMenu();
  void ShowPauseMenu();
  /**
   * Closes the visible menu, also the settings menu (the next Update() reports
   * kSettingsClosed then)
   */
  void Hide();
  /**
   * Updates the HUD (it is only drawn when it changed)
   */
  void SetHud(const Hud& hud);
  /**
   * @return false if the HUD could not be loaded (e.g. missing UI folder)
   */
  bool HasHud() const;
  /**
   * Shows or hides the controls (GetHelp) next to the HUD
   */
  void SetHelpVisible(bool visible);
  /**
   * @return false if the help could not be loaded (e.g. missing UI folder)
   */
  bool HasHelp() const;
  /**
   * Returns from the settings menu to the menu it was opened from (like its
   * Back button)
   * @return false if the settings menu was not open
   */
  bool Back();
  bool IsVisible() const;

  // Input, forwarded from the GLFW callbacks
  void OnKey(int key, int action, int mods);
  void OnChar(unsigned int codepoint);
  void OnCursorPos(double x, double y);
  void OnCursorEnter(bool entered);
  void OnMouseButton(int button, int action, int mods);
  void OnScroll(double y_offset);
  /**
   * Must be called when the framebuffer size (in pixels) changes. The menus are
   * scaled to it (MenuScale).
   */
  void OnFramebufferResized(int width, int height);

  void Update();
  /**
   * Draws the HUD and the visible menu over the content of the default
   * framebuffer
   */
  void Render();

 private:
  struct Impl;  // Keeps the RmlUi headers out of the game code
  std::unique_ptr<Impl> impl_;
};
}  // namespace ui
}  // namespace bibo

#endif  // BIBO_UI_MENU_HPP_
