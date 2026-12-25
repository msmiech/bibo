#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <string>

#include "Util/Settings.hpp"

using bibo::Settings;

namespace {
/**
 * A settings file in the temporary folder, deleted at the end of the test
 */
class TemporaryFile {
 public:
  TemporaryFile()
      : path_(std::filesystem::temp_directory_path() /
              "bibo_settings_test.cfg") {}
  ~TemporaryFile() {
    std::error_code ignored;
    std::filesystem::remove(path_, ignored);
  }
  TemporaryFile(const TemporaryFile&) = delete;
  TemporaryFile& operator=(const TemporaryFile&) = delete;

  std::string Path() const { return path_.string(); }

 private:
  std::filesystem::path path_;
};
}  // namespace

TEST_CASE("The debug information is hidden until the player asks for it",
          "[settings]") {
  CHECK_FALSE(Settings().show_debug_info);
  CHECK_FALSE(Settings().show_help);

  TemporaryFile file;
  SECTION("Also with the settings saved by an earlier version") {
    // It showed the frame time by default and saved that like a choice
    std::ofstream(file.Path()) << "show_frame_time = true\nmusic = false\n";
    Settings settings;
    REQUIRE(settings.Load(file.Path()));
    CHECK_FALSE(settings.show_debug_info);
    CHECK_FALSE(settings.music);  // everything else is kept
  }
  SECTION("Switched on it stays on") {
    Settings saved;
    saved.show_debug_info = true;
    REQUIRE(saved.Save(file.Path()));
    Settings settings;
    REQUIRE(settings.Load(file.Path()));
    CHECK(settings.show_debug_info);
  }
}
