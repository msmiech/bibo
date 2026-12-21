#include <GLFW/glfw3.h>

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <vector>

#include "TestSupport.hpp"
#include "UI/Menu.hpp"
#include "Util/Settings.hpp"

using bibo::Settings;
using bibo::test::AssetWorkingDirectory;
using bibo::test::GlContext;
using bibo::ui::Menu;
using bibo::ui::MenuAction;

TEST_CASE("The settings are saved however the settings menu is closed",
          "[gl][menu]") {
  GlContext gl;
  AssetWorkingDirectory assets;
  Settings settings;
  std::vector<MenuAction> actions;
  Menu menu(&gl.Window(), settings,
            [&](MenuAction action) { actions.push_back(action); });
  auto press = [&](int key) {
    menu.OnKey(key, GLFW_PRESS, 0);
    menu.OnKey(key, GLFW_RELEASE, 0);
    menu.Update();
  };
  auto closed = [&]() {
    return std::ranges::count(actions, MenuAction::kSettingsClosed);
  };

  menu.ShowPauseMenu();
  menu.Update();
  REQUIRE(menu.IsVisible());

  SECTION("Resuming from the pause menu closes no settings") {
    menu.Hide();
    menu.Update();
    CHECK_FALSE(menu.IsVisible());
    CHECK(closed() == 0);
  }

  SECTION("In the settings menu") {
    // Resume, Restart, Settings
    press(GLFW_KEY_DOWN);
    press(GLFW_KEY_DOWN);
    press(GLFW_KEY_ENTER);
    CHECK(closed() == 0);

    SECTION("Back (ESC) returns to the pause menu") {
      REQUIRE(menu.Back());  // it is open
      menu.Update();
      CHECK(menu.IsVisible());
      CHECK(closed() == 1);
      // Only once
      menu.Hide();
      menu.Update();
      CHECK(closed() == 1);
    }

    SECTION("The Start button of a gamepad goes right back to the game") {
      menu.Hide();
      menu.Update();
      CHECK_FALSE(menu.IsVisible());
      CHECK(closed() == 1);
      CHECK_FALSE(menu.Back());
    }
  }
}
