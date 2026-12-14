// Modified for Omarchy Arabizi on 2026-12-14 from Laren 0.3.5.
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/candidate.h"
#include "dict/trie.h"
#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace laren::core {

// A single mapping rule: Latin token -> possible Arabic expansions
struct MappingRule {
    std::string_view latin;                   // e.g., "sh", "3'", "a"
    std::span<const char32_t> arabic_options; // e.g., {ش} or {س, ص}
};

// The rule engine applies Arabizi mapping rules to expand a Latin string
// into all plausible Arabic skeletal forms.
class RuleEngine {
  public:
    RuleEngine();

    // Search only prefixes that lead to real dictionary words.
    std::vector<Candidate> search(std::string_view input, const dict::Trie& trie,
                                  size_t limit) const;

    // Expand a normalized Latin input into Arabic skeletal forms.
    // Returns up to max_results candidates (beam-pruned).
    std::vector<std::u32string> expand(std::string_view input, size_t max_results = 32) const;

  private:
    struct MappingEntry {
        std::string latin;
        std::vector<std::u32string> arabic; // each option can be multi-char
        std::vector<std::array<double, 3>> costs{};
        bool allowed(std::u32string_view out, bool initial, bool final) const {
            if (initial && out.empty())
                return false;
            if (latin == "eh" || latin == "ah" || latin == "an")
                return !initial && final;
            if (latin == "o" && (out == U"ه" || out == U"ا"))
                return !initial && final;
            if (latin == "e" && (out == U"ه" || out == U"ة"))
                return !initial && final;
            return true;
        }
    };

    friend struct TrainingRules;

    // Sorted longest-first for greedy matching
    std::vector<MappingEntry> mappings_;

    // Recursive DFS expansion
    void expand_dfs(std::string_view input, size_t pos, std::u32string& current,
                    std::vector<std::u32string>& results, size_t max_results) const;
};

} // namespace laren::core
