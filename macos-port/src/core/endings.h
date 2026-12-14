#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace laren::core {
// Common Egyptian recipient and object endings on a small set of verbs.
// Return no suggestions when the stem or ending is not recognized.
std::vector<std::u32string> recipientForms(std::string_view input);
} // namespace laren::core
