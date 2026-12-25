#include "Achievements.hpp"

#include <algorithm>
#include <utility>

namespace bibo::scene {

const std::vector<Achievements::Definition>& Achievements::GetDefinitions() {
  static const std::vector<Definition> kDefinitions = {
      {"rescue", "A whale of a morning",
       "Push the stranded whale back into the sea", Statistic::kRescues, 1.0f},
      {"first_honey", "Sweet tooth", "Collect a honeycomb",
       Statistic::kHoneycombs, 1.0f},
      {"honey_15", "Busy bear", "Collect 15 honeycombs", Statistic::kHoneycombs,
       15.0f},
      {"honey_30", "Golden bear", "Collect all 30 honeycombs",
       Statistic::kHoneycombs, 30.0f},
      {"race", "Around the island", "Complete Bober's race",
       Statistic::kRacesWon, 1.0f},
      {"race_fast", "Faster than a beaver",
       "Complete the race in less than 90 seconds", Statistic::kFastRaces,
       1.0f},
      {"fishing", "Gone fishing", "Catch a salmon from every pool for Mishka",
       Statistic::kFishingTrips, 1.0f},
      {"salmon_20", "Catch of the day", "Eat 20 salmon", Statistic::kSalmon,
       20.0f},
      {"stones", "Ghost hunter", "Tell Chonk about the standing stones",
       Statistic::kStonesReports, 1.0f},
      {"places_5", "Explorer", "Visit 5 special places of the island",
       Statistic::kPlaces, 5.0f},
      {"swim_500", "Sea bear", "Swim 500 metres", Statistic::kSwum, 500.0f},
      {"letters", "Message in a bottle", "Read all letters of the captain",
       Statistic::kLetters, 5.0f},
      {"treasure", "Treasure hunter", "Open the captain's chest",
       Statistic::kTreasures, 1.0f},
      {"dolphins", "One of the pod", "Swim with the dolphins",
       Statistic::kDolphins, 1.0f},
      {"whale", "There she blows!", "See the whale", Statistic::kWhales, 1.0f},
      {"star", "Make a wish", "Find a fallen star in time", Statistic::kStars,
       1.0f},
      {"star_5", "Stargazer", "Find 5 fallen stars", Statistic::kStars, 5.0f},
      {"fireflies", "Follow the lights",
       "Let the fireflies lead you to a honeycomb", Statistic::kFireflies,
       1.0f},
      {"jumps_200", "Spring in the step", "Jump 200 times", Statistic::kJumps,
       200.0f},
      {"hedgehog", "Ouch!", "Bump into a hedgehog", Statistic::kHedgehogs,
       1.0f}};
  return kDefinitions;
}

const char* Achievements::GetName(Statistic statistic) {
  static const char* const kNames[kStatisticCount] = {
      "honeycombs",    "letters",   "treasures",      "races_won", "fast_races",
      "fishing_trips", "salmon",    "stones_reports", "places",    "swum",
      "jumps",         "hedgehogs", "stars",          "fireflies", "whales",
      "dolphins",      "rescues"};
  return kNames[static_cast<std::size_t>(statistic)];
}

void Achievements::Raise(Statistic statistic, float value) {
  float& current = values_[static_cast<std::size_t>(statistic)];
  current = std::max(current, value);
  const std::vector<Definition>& definitions = GetDefinitions();
  for (std::size_t i = 0; i < definitions.size(); ++i) {
    if (!unlocked_[i] && definitions[i].statistic == statistic &&
        current >= definitions[i].goal) {
      unlocked_[i] = true;
      news_.push_back(i);
    }
  }
}

int Achievements::GetUnlockedCount() const {
  return static_cast<int>(std::ranges::count(unlocked_, true));
}

float Achievements::GetProgress(std::size_t achievement) const {
  if (unlocked_[achievement]) {
    return 1.0f;
  }
  const Definition& definition = GetDefinitions()[achievement];
  return std::clamp(Get(definition.statistic) / definition.goal, 0.0f, 1.0f);
}

std::vector<std::size_t> Achievements::TakeUnlocked() {
  return std::exchange(news_, {});
}

bool Achievements::Restore(const std::string& id) {
  const std::vector<Definition>& definitions = GetDefinitions();
  for (std::size_t i = 0; i < definitions.size(); ++i) {
    if (id == definitions[i].id) {
      unlocked_[i] = true;
      std::erase(news_, i);
      return true;
    }
  }
  return false;
}

}  // namespace bibo::scene
