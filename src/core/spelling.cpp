#include "core/spelling.h"
#include "core/personal.h"
#include "util/unicode.h"
#include <algorithm>
#include <array>
#include <utility>

namespace laren::core {
namespace {
struct Key {
    char32_t letter;
    std::string_view latin;
};
// The popup shows these exact same key bindings.
constexpr Key keys[] = {
    {U'ا', "a"},  {U'ب', "b"}, {U'ت', "t"},  {U'ث', "th"}, {U'ج', "g"}, {U'ح', "7"},
    {U'خ', "5"},  {U'د', "d"}, {U'ذ', "dh"}, {U'ر', "r"},  {U'ز', "z"}, {U'س', "s"},
    {U'ش', "sh"}, {U'ص', "9"}, {U'ض', "D"},  {U'ط', "6"},  {U'ظ', "Z"}, {U'ع', "3"},
    {U'غ', "8"},  {U'ف', "f"}, {U'ق', "q"},  {U'ك', "k"},  {U'ل', "l"}, {U'م', "m"},
    {U'ن', "n"},  {U'ه', "h"}, {U'و', "w"},  {U'ي', "y"},  {U'ء', "2"}, {U'أ', "A"},
    {U'إ', "E"},  {U'آ', "M"}, {U'ة', "e"},  {U'ى', "Y"},  {U'ؤ', "W"}, {U'ئ', "I"}};
} // namespace
std::string Spelling::alphabet() {
    std::string data;
    for (auto key : keys) {
        if (!data.empty())
            data += " ";
        data += util::encode_codepoint(key.letter);
        data += key.latin;
    }
    return data;
}
Spelling::Spelling(std::string input, std::vector<std::string> options, size_t initial)
    : latin(std::move(input)), guesses(std::move(options)) {
    if (guesses.empty())
        guesses.push_back(latin);
    select(initial < guesses.size() ? initial : 0);
}
void Spelling::select(size_t index) {
    if (index >= guesses.size())
        return;
    selected = index;
    draft = util::utf8_to_utf32(guesses[index]);
    selectAll();
}
void Spelling::cycle(int direction) {
    select((selected + guesses.size() + direction) % guesses.size());
}
bool Spelling::literal() const {
    return !draft.empty() && draft[0] < 128 && draft[0] != U' ';
}

void Spelling::type(char c) {
    if (c == 'h' && pending_ && !replace && pos) {
        char32_t combined = 0;
        switch (pending_) {
        case 's':
            combined = U'ش';
            break;
        case 'k':
            combined = U'خ';
            break;
        case 'g':
            combined = U'غ';
            break;
        case 't':
            combined = U'ث';
            break;
        case 'd':
            combined = U'ذ';
            break;
        }
        if (combined) {
            draft[pos - 1] = combined;
            pending_ = 0;
            return;
        }
    }
    char32_t result = 0;
    for (auto key : keys) {
        if (key.latin.size() == 1 && c == key.latin.front())
            result = key.letter;
    }
    switch (c) {
    case '4':
        result = U'ش';
        break;
    case 'i':
        result = U'ي';
        break;
    case 'j':
        result = U'ج';
        break;
    case 'o':
    case 'u':
        result = U'و';
        break;
    case 'x':
        result = U'خ';
        break;
    case 'p':
        result = U'ة';
        break;
    case 'c':
        result = U'ك';
        break;
    case 'v':
        result = U'ف';
        break;
    case 'H':
        result = U'ح';
        break;
    case 'S':
        result = U'ص';
        break;
    case 'T':
        result = U'ط';
        break;
    case '\'':
        result = U'ء';
        break;
    case ' ':
        result = U' ';
        break;
    }
    if (!result && c >= 'A' && c <= 'Z') {
        type(c - 'A' + 'a');
        return;
    }
    if (!result) {
        message = "Use the letters and numbers shown below.";
        return;
    }
    insert(result);
    if (message.empty())
        pending_ = c;
}

void Spelling::insert(char32_t ch) {
    if (replace || literal())
        clear();
    if (draft.size() >= 128) {
        message = "This spelling is full.";
        return;
    }
    if (ch == U' ' && (!pos || draft[pos - 1] == U' '))
        return;
    draft.insert(pos++, 1, ch);
    pending_ = 0;
    message.clear();
}
void Spelling::erase(bool back) {
    if (replace || literal()) {
        clear();
        return;
    }
    if (back && pos)
        draft.erase(--pos, 1);
    if (!back && pos < draft.size())
        draft.erase(pos, 1);
    pending_ = 0;
    message.clear();
}
void Spelling::move(int direction) {
    if (literal())
        return;
    if (replace)
        pos = direction > 0 ? draft.size() : 0;
    else if (direction < 0 && pos)
        --pos;
    else if (direction > 0 && pos < draft.size())
        ++pos;
    replace = false;
    pending_ = 0;
    message.clear();
}
void Spelling::home(bool end) {
    if (literal())
        return;
    pos = end ? draft.size() : 0;
    replace = false;
    pending_ = 0;
    message.clear();
}
void Spelling::clear() {
    draft.clear();
    pos = 0;
    replace = false;
    pending_ = 0;
    message.clear();
}
void Spelling::selectAll() {
    replace = true;
    pos = draft.size();
    pending_ = 0;
    message.clear();
}
std::string Spelling::text() const {
    return util::utf32_to_utf8(draft);
}
std::string Spelling::value() const {
    if (literal())
        return text() == latin ? "=" : "";
    auto v = text();
    auto start = v.find_first_not_of(' ');
    if (start == v.npos)
        return {};
    v = v.substr(start, v.find_last_not_of(' ') - start + 1);
    return PersonalWords::valid(v) ? v : "";
}
} // namespace laren::core
