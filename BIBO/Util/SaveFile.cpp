#include "SaveFile.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

namespace bibo {

using std::string;

namespace {
string Trim(const string& text) {
  const auto begin = text.find_first_not_of(" \t\r");
  if (begin == string::npos) {
    return "";
  }
  return text.substr(begin, text.find_last_not_of(" \t\r") - begin + 1);
}
}  // namespace

bool SaveFile::Load(const string& path) {
  std::ifstream file(path);
  if (!file) {
    return false;
  }
  string line;
  while (std::getline(file, line)) {
    const auto separator = line.find('=');
    if (line.empty() || line[0] == '#' || separator == string::npos) {
      continue;
    }
    values_[Trim(line.substr(0, separator))] = Trim(line.substr(separator + 1));
  }
  return true;
}

bool SaveFile::Save(const string& path) const {
  const string temporary = path + ".new";
  {
    std::ofstream file(temporary);
    file << "# The progress in BIBO, written by the game. Delete this file to "
            "start from the beginning.\n";
    for (const auto& [name, value] : values_) {
      file << name << " = " << value << '\n';
    }
    file.close();
    if (!file) {
      return false;
    }
  }
  std::error_code error;
  std::filesystem::rename(temporary, path, error);  // replaces the old file
  return !error;
}

void SaveFile::Set(const string& name, float value) {
  std::ostringstream text;
  text << value;
  values_[name] = text.str();
}

string SaveFile::Get(const string& name) const {
  const auto entry = values_.find(name);
  return entry == values_.end() ? "" : entry->second;
}

float SaveFile::GetNumber(const string& name) const {
  float value = 0.0f;
  if ((std::istringstream(Get(name)) >> value).fail() ||
      !std::isfinite(value) || value < 0.0f) {
    return 0.0f;
  }
  return value;
}

}  // namespace bibo
