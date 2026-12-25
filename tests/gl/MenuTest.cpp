#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "TestSupport.hpp"
#include "UI/Menu.hpp"
#include "Util/Settings.hpp"

using bibo::Settings;
using bibo::test::AssetWorkingDirectory;
using bibo::test::GlContext;
using bibo::ui::Menu;
using bibo::ui::MenuAction;
using bibo::ui::MenuScale;

namespace {
/**
 * Collects what is printed to std::cerr, e.g. the warnings of RmlUi
 */
class CapturedErrors {
 public:
  CapturedErrors() : previous_(std::cerr.rdbuf(text_.rdbuf())) {}
  ~CapturedErrors() { std::cerr.rdbuf(previous_); }
  CapturedErrors(const CapturedErrors&) = delete;
  CapturedErrors& operator=(const CapturedErrors&) = delete;

  std::string Text() const { return text_.str(); }

 private:
  std::ostringstream text_;
  std::streambuf* previous_;
};
}  // namespace

TEST_CASE("The menus are scaled to the window", "[menu]") {
  CHECK(MenuScale(1280, 720) == Catch::Approx(1.0f));
  CHECK(MenuScale(3840, 2160) == Catch::Approx(3.0f));
  CHECK(MenuScale(800, 600) == Catch::Approx(600.0f / 720.0f));
  // A narrow window: the panels (up to 700 dp wide) still fit into it
  CHECK(700.0f * MenuScale(500, 900) < 500.0f);
}

TEST_CASE("The documents of the menus have no mistakes", "[gl][menu]") {
  GlContext gl;
  AssetWorkingDirectory assets;
  Settings settings;
  CapturedErrors errors;
  Menu menu(&gl.Window(), settings, [](MenuAction) {});
  auto draw = [&]() {
    menu.Update();
    menu.Render();
  };
  menu.ShowMainMenu();
  draw();
  menu.ShowPauseMenu();
  draw();
  for (int key : {GLFW_KEY_DOWN, GLFW_KEY_DOWN, GLFW_KEY_ENTER}) {
    menu.OnKey(key, GLFW_PRESS, 0);
    menu.OnKey(key, GLFW_RELEASE, 0);
    draw();
  }
  REQUIRE(menu.Back());  // the settings were open
  menu.Hide();
  REQUIRE(menu.HasHelp());
  menu.SetHelpVisible(true);
  draw();
  CHECK(errors.Text().empty());
  CHECK(gl.Errors().empty());
}

TEST_CASE("The game is seen blurred through the glass of the menus",
          "[gl][menu]") {
  const int width = 1280, height = 720;
  GlContext gl(width, height);
  AssetWorkingDirectory assets;
  Settings settings;
  Menu menu(&gl.Window(), settings, [](MenuAction) {});
  // The image that the menu is laid out for (the window can be smaller)
  menu.OnFramebufferResized(width, height);
  glViewport(0, 0, width, height);

  struct Pixel {
    unsigned char r, g, b, a;
  };
  // A part of the pause menu left of the buttons, without any text: the game
  // behind it is an area in one color or stripes of 4 pixels
  const int part_width = 24;
  auto draw = [&](float even, float odd) {
    glEnable(GL_SCISSOR_TEST);
    for (int x = 0; x < width; x += 4) {
      float brightness = x / 4 % 2 == 0 ? even : odd;
      glScissor(x, 0, 4, height);
      // Any alpha: the menu must not depend on it
      glClearColor(brightness, brightness, brightness, 0.3f);
      glClear(GL_COLOR_BUFFER_BIT);
    }
    glDisable(GL_SCISSOR_TEST);
    menu.Update();
    menu.Render();
    std::vector<Pixel> pixels(part_width);
    glReadPixels(width / 2 - 200, height / 2, part_width, 1, GL_RGBA,
                 GL_UNSIGNED_BYTE, pixels.data());
    return pixels;
  };
  auto luminance = [](Pixel pixel) {
    auto linear = [](unsigned char value) {
      return std::pow(static_cast<float>(value) / 255.0f, 2.2f);
    };
    return 0.2126f * linear(pixel.r) + 0.7152f * linear(pixel.g) +
           0.0722f * linear(pixel.b);
  };

  menu.ShowPauseMenu();
  const Pixel white = draw(1.0f, 1.0f)[0];
  const Pixel black = draw(0.0f, 0.0f)[0];
  // Transparent
  CHECK(white.g > black.g + 20);
  // The text (#fff3d9) can be read in front of white, with the contrast that
  // the WCAG asks for
  const float text = luminance({0xff, 0xf3, 0xd9, 0xff});
  CHECK((text + 0.05f) / (luminance(white) + 0.05f) > 4.5f);
  // Frosted: the stripes run together
  int lowest = 255, highest = 0;
  for (Pixel pixel : draw(1.0f, 0.0f)) {
    lowest = std::min<int>(lowest, pixel.g);
    highest = std::max<int>(highest, pixel.g);
  }
  CHECK(lowest > black.g + 5);
  CHECK(highest - lowest < 8);

  // Next to the menu the game stays as it is
  menu.Hide();
  menu.SetHelpVisible(true);
  draw(0.5f, 0.5f);
  Pixel beside;
  glReadPixels(width - 100, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE,
               &beside);
  CHECK(std::abs(beside.g - 128) <= 1);
  CHECK(gl.Errors().empty());
}

TEST_CASE("Every button can be clicked, whatever the size of the window",
          "[gl][menu]") {
  GlContext gl;
  AssetWorkingDirectory assets;
  Settings settings;
  std::vector<MenuAction> actions;
  Menu menu(&gl.Window(), settings,
            [&](MenuAction action) { actions.push_back(action); });

  struct Size {
    int width, height;
  };
  for (Size size : {Size{640, 480}, Size{800, 600}, Size{500, 900},
                    Size{1280, 720}, Size{2560, 1080}, Size{3840, 2160}}) {
    CAPTURE(size.width, size.height);
    menu.OnFramebufferResized(size.width, size.height);
    const float scale = MenuScale(size.width, size.height);
    // Clicks from the top to the bottom, returns what the buttons did
    auto click_all = [&](float x) {
      actions.clear();
      int settings_opened = 0;
      for (float y = 0.0f; y < static_cast<float>(size.height);
           y += 20.0f * scale) {
        menu.OnCursorPos(x, y);
        menu.OnMouseButton(GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
        menu.OnMouseButton(GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);
        menu.Update();
        settings_opened += menu.Back() ? 1 : 0;
        menu.Update();
      }
      CHECK(settings_opened > 0);
      std::vector<MenuAction> result = actions;
      // Opening the settings menu refreshes its values, closing it is reported
      std::erase(result, MenuAction::kGraphicsChanged);
      std::erase(result, MenuAction::kSettingsClosed);
      result.erase(std::unique(result.begin(), result.end()), result.end());
      return result;
    };

    menu.ShowMainMenu();
    menu.Update();
    CHECK(click_all(200.0f * scale) ==
          std::vector<MenuAction>{MenuAction::kStart, MenuAction::kQuit});
    menu.ShowPauseMenu();
    menu.Update();
    CHECK(click_all(0.5f * static_cast<float>(size.width)) ==
          std::vector<MenuAction>{MenuAction::kResume, MenuAction::kRestart,
                                  MenuAction::kMainMenu, MenuAction::kQuit});
  }
}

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
