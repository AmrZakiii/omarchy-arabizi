#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace laren::core {

// Ephemeral draft for one underlined word. No language model or history.
class Spelling {
  public:
    Spelling(std::string latin, std::vector<std::string> guesses, size_t initial);
    void select(size_t index);
    void cycle(int direction);
    void type(char latin);
    void insert(char32_t ch);
    void erase(bool back);
    void move(int direction);
    void home(bool end);
    void clear();
    void selectAll();
    std::string text() const;
    std::string value() const;
    static std::string alphabet();
    std::string latin;
    std::vector<std::string> guesses;
    std::u32string draft;
    size_t pos = 0, selected = 0;
    bool replace = true;
    std::string message;

  private:
    char pending_ = 0;
    bool literal() const;
};
} // namespace laren::core
