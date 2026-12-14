#pragma once
#include <string>
#include <string_view>
namespace laren::core {
std::string modelSpelling(std::string_view key);
bool matchesDigits(std::string_view key, std::u32string_view word);
bool looksLikeIdentifier(std::string_view text);
} // namespace laren::core
