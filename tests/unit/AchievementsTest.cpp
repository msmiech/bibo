#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include "Scene/Achievements.hpp"
#include "Scene/Honeycombs.hpp"
#include "Scene/Notices.hpp"
#include "Scene/OpenSea.hpp"
#include "Util/SaveFile.hpp"

using bibo::SaveFile;
using bibo::scene::Achievements;
using bibo::scene::kStatisticCount;
using bibo::scene::Notice;
using bibo::scene::Notices;
using bibo::scene::Statistic;
using Catch::Matchers::WithinAbs;

namespace {
std::size_t Find(const std::string& id) {
  const auto& definitions = Achievements::GetDefinitions();
  for (std::size_t i = 0; i < definitions.size(); ++i) {
    if (definitions[i].id == id) {
      return i;
    }
  }
  FAIL("No achievement " << id);
  return 0;
}

/**
 * A file that is gone after the test
 */
struct TemporaryFile {
  std::filesystem::path path;

  explicit TemporaryFile(const std::string& name)
      : path(std::filesystem::temp_directory_path() / name) {
    std::filesystem::remove(path);
  }
  ~TemporaryFile() {
    std::error_code error;
    std::filesystem::remove(path, error);
  }
  TemporaryFile(const TemporaryFile&) = delete;
  TemporaryFile& operator=(const TemporaryFile&) = delete;
};
}  // namespace

TEST_CASE("Every achievement is well defined and can be reached",
          "[achievements]") {
  std::set<std::string> ids, titles;
  for (const Achievements::Definition& definition :
       Achievements::GetDefinitions()) {
    CAPTURE(definition.id);
    CHECK(ids.insert(definition.id).second);
    CHECK(titles.insert(definition.title).second);
    CHECK(std::string(definition.text).size() > 5);
    CHECK(definition.goal > 0.0f);
    // The save file has them in one line, separated by spaces
    CHECK(std::string(definition.id).find_first_of(" =#") == std::string::npos);
    // Not more than there is on the island
    if (definition.statistic == Statistic::kHoneycombs) {
      CHECK(definition.goal <= bibo::scene::Honeycombs::kCount);
    }
    if (definition.statistic == Statistic::kLetters) {
      CHECK(definition.goal <= bibo::scene::OpenSea::kLetterCount);
    }
  }
  std::set<std::string> names;
  for (std::size_t i = 0; i < kStatisticCount; ++i) {
    CHECK(
        names.insert(Achievements::GetName(static_cast<Statistic>(i))).second);
  }
}

TEST_CASE("An achievement is unlocked once, when its goal is reached",
          "[achievements]") {
  Achievements achievements;
  const std::size_t stargazer = Find("star_5"), first = Find("star");
  achievements.Add(Statistic::kStars);
  CHECK(achievements.TakeUnlocked() == std::vector<std::size_t>{first});
  CHECK(achievements.TakeUnlocked().empty());
  CHECK_THAT(achievements.GetProgress(stargazer), WithinAbs(0.2f, 1e-5f));
  achievements.Add(Statistic::kStars, 3.0f);
  CHECK_FALSE(achievements.IsUnlocked(stargazer));
  achievements.Add(Statistic::kStars);
  CHECK(achievements.TakeUnlocked() == std::vector<std::size_t>{stargazer});
  achievements.Add(Statistic::kStars, 10.0f);
  CHECK(achievements.TakeUnlocked().empty());
  CHECK(achievements.GetProgress(stargazer) == 1.0f);
  CHECK(achievements.GetUnlockedCount() == 2);
}

TEST_CASE("A statistic never goes down", "[achievements]") {
  Achievements achievements;
  achievements.Raise(Statistic::kPlaces, 4.0f);
  achievements.Raise(Statistic::kPlaces, 2.0f);
  CHECK(achievements.Get(Statistic::kPlaces) == 4.0f);
}

TEST_CASE("An achievement of the save file is not told again",
          "[achievements][save]") {
  Achievements achievements;
  CHECK(achievements.Restore("whale"));
  CHECK_FALSE(achievements.Restore("no_such_thing"));
  achievements.Raise(Statistic::kWhales, 1.0f);
  CHECK(achievements.IsUnlocked(Find("whale")));
  CHECK(achievements.TakeUnlocked().empty());
}

TEST_CASE("The progress is written to a file and read again", "[save]") {
  TemporaryFile file("bibo_test_progress.cfg");
  SaveFile written;
  written.Set("honeycombs", "0101");
  written.Set("count_swum", 123.5f);
  written.Set("achievements", "whale star");
  REQUIRE(written.Save(file.path.string()));
  // Again over the old file
  written.Set("honeycombs", "0111");
  REQUIRE(written.Save(file.path.string()));

  SaveFile read;
  REQUIRE(read.Load(file.path.string()));
  CHECK(read.Get("honeycombs") == "0111");
  CHECK(read.Get("achievements") == "whale star");
  CHECK_THAT(read.GetNumber("count_swum"), WithinAbs(123.5f, 1e-3f));
  CHECK(read.Get("unknown").empty());
  CHECK(read.GetNumber("unknown") == 0.0f);
  // Nothing is left behind
  CHECK_FALSE(std::filesystem::exists(file.path.string() + ".new"));
}

TEST_CASE("A missing or damaged file is no progress", "[save]") {
  TemporaryFile file("bibo_test_damaged.cfg");
  SaveFile save;
  CHECK_FALSE(save.Load(file.path.string()));
  {
    std::ofstream damaged(file.path);
    damaged << "# comment = 5\n\nno separator\n  jumps  =  12  \r\n"
               "swum = -3\nstars = many\nwhales = nan\nsalmon = 1e99\n";
  }
  REQUIRE(save.Load(file.path.string()));
  CHECK(save.Get("# comment").empty());
  CHECK(save.GetNumber("jumps") == 12.0f);
  CHECK(save.GetNumber("swum") == 0.0f);
  CHECK(save.GetNumber("stars") == 0.0f);
  CHECK(save.GetNumber("whales") == 0.0f);
  CHECK(save.GetNumber("salmon") == 0.0f);
  // A folder that does not exist
  CHECK_FALSE(save.Save((file.path / "missing" / "progress.cfg").string()));
}

TEST_CASE("The cards are shown one after the other", "[notices]") {
  Notices notices;
  const Notice first{Notice::Kind::kInfo, "First", "text"};
  const Notice letter{Notice::Kind::kLetter, "Letter", "text"};
  CHECK(notices.GetShown() == nullptr);
  notices.Push(first);
  notices.Push(letter);
  notices.Update(0.01f, true);
  REQUIRE(notices.GetShown() != nullptr);
  CHECK(*notices.GetShown() == first);

  // Time stands still while the player cannot read it
  notices.Update(100.0f, false);
  CHECK(*notices.GetShown() == first);
  notices.Update(Notices::kTime - 0.1f, true);
  REQUIRE(notices.GetShown() != nullptr);
  notices.Update(0.2f, true);
  CHECK(notices.GetShown() == nullptr);  // a moment without a card
  notices.Update(Notices::kPause, true);
  REQUIRE(notices.GetShown() != nullptr);
  CHECK(*notices.GetShown() == letter);
  // A letter takes longer to read
  notices.Update(Notices::kTime + 1.0f, true);
  CHECK(notices.GetShown() != nullptr);
  notices.Update(Notices::kLetterTime, true);
  CHECK(notices.GetShown() == nullptr);

  notices.Push(first);
  notices.Clear();
  notices.Update(1.0f, true);
  CHECK(notices.GetShown() == nullptr);
}
