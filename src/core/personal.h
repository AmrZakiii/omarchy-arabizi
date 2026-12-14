#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace laren::core {

// Explicitly chosen spellings only. Never write candidates or typing history.
class PersonalWords {
  public:
    explicit PersonalWords(std::filesystem::path path) : path_(std::move(path)) {}
    static std::string key(std::string_view latin);
    static bool valid(std::string_view word);
    bool reload();
    // An empty choice forgets the previous entry. "=" means keep Latin text.
    bool set(std::string_view latin, std::string_view choice);
    std::string get(std::string_view latin) const;

  private:
    using Entries = std::map<std::string, std::string>;
    std::filesystem::path path_;
    Entries entries_;
    bool read(Entries& entries) const;
};

} // namespace laren::core
