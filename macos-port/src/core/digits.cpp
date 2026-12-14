#include "core/digits.h"
namespace laren::core {
// The neural model uses different Latin conventions for some numbers. Spell
// them out for that model, then enforce the user's number sounds in order.
std::string modelSpelling(std::string_view key) {
    std::string result;
    for (size_t i = 0; i < key.size(); ++i) {
        const bool modified = i + 1 < key.size() && key[i + 1] == '\'';
        if (modified && key[i] == '3') {
            result += "gh";
            ++i;
        } else if (modified && key[i] == '7') {
            result += "kh";
            ++i;
        } else if (modified && key[i] == '6') {
            result += 'z';
            ++i;
        } else if (modified && key[i] == '9') {
            result += 'd';
            ++i;
        } else if (key[i] == '4')
            result += "sh";
        else if (key[i] == '8')
            result += "gh";
        else if (key[i] == '9')
            result += 's';
        else if (key[i] == '6')
            result += 't';
        else
            result += key[i];
    }
    return result;
}

bool matchesDigits(std::string_view key, std::u32string_view word) {
    size_t at = 0;
    for (size_t i = 0; i < key.size(); ++i) {
        if (i && key[i] == key[i - 1])
            continue;
        bool modified = i + 1 < key.size() && key[i + 1] == '\'';
        std::u32string_view sound;
        switch (key[i]) {
        case '2':
            sound = U"قأإءؤئآ";
            break;
        case '3':
            sound = modified ? U"غ" : U"ع";
            break;
        case '4':
            sound = U"ش";
            break;
        case '5':
            sound = U"خ";
            break;
        case '6':
            sound = modified ? U"ظ" : U"ط";
            break;
        case '7':
            sound = modified ? U"خ" : U"ح";
            break;
        case '8':
            sound = U"غ";
            break;
        case '9':
            sound = modified ? U"ض" : U"ص";
            break;
        default:
            continue;
        }
        at = word.find_first_of(sound, at);
        if (at == word.npos)
            return false;
        ++at;
    }
    return true;
}

// Keep ordinary numbers, version strings and uppercase device codes intact.
// Explicit or saved spellings still have priority in the input state.
bool looksLikeIdentifier(std::string_view text) {
    constexpr std::string_view numbers = "0123456789";
    constexpr std::string_view uppercase = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    if (text.find_first_of("01") != text.npos)
        return true;
    auto digit = text.find_first_of(numbers);
    if (digit == text.npos)
        return false;
    if (digit == 0) {
        const auto tail = text.find_first_not_of(numbers);
        return tail == text.npos ||
               (text.size() - tail <= 2 && text.find_first_not_of(uppercase, tail) == text.npos);
    }
    return text.find_first_not_of(numbers, digit) == text.npos &&
           (((text.starts_with("v") || text.starts_with("V")) && digit == 1) ||
            (digit > 1 && text.find_first_not_of(uppercase) == digit));
}
} // namespace laren::core
