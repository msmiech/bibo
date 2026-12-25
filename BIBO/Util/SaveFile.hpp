#ifndef BIBO_UTIL_SAVEFILE_HPP_
#define BIBO_UTIL_SAVEFILE_HPP_
#include <map>
#include <string>

namespace bibo {
/**
 * The progress of the player in a text file with one "name = value" line per
 * entry, like the settings (but in a file of its own: resetting the settings
 * must not delete the progress).
 */
class SaveFile {
 public:
  /**
   * @return false if there is no such file (e.g. on the first start), the
   * entries stay as they were then
   */
  bool Load(const std::string& path);
  /**
   * Replaces the file at once, so that a crash or a full disk while writing
   * does not leave half a file
   */
  bool Save(const std::string& path) const;

  void Set(const std::string& name, const std::string& value) {
    values_[name] = value;
  }
  void Set(const std::string& name, float value);
  /**
   * @return The value, an empty text if there is no such entry
   */
  std::string Get(const std::string& name) const;
  /**
   * @return The value as a number, 0 if there is none or if it is no positive
   * number
   */
  float GetNumber(const std::string& name) const;

 private:
  std::map<std::string, std::string> values_;
};
}  // namespace bibo

#endif  // BIBO_UTIL_SAVEFILE_HPP_
