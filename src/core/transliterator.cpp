// Modified for Omarchy Arabizi on 2026-12-14 from Laren 0.3.5.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/transliterator.h"
#include <algorithm>
#include <cctype>
#include <unordered_set>

namespace laren::core {

Transliterator::Transliterator(Config config) : config_(config) {
}

void Transliterator::set_dictionary(std::shared_ptr<dict::Dictionary> dict) {
    dictionary_ = std::move(dict);
}

std::string Transliterator::normalize(std::string_view input) {
    std::string result;
    result.reserve(input.size());

    char prev = '\0';
    int repeat_count = 0;

    for (char ch : input) {
        char lower = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));

        // Collapse runs of 3+ identical characters to 2
        if (lower == prev) {
            repeat_count++;
            if (repeat_count >= 2) {
                continue;
            }
        } else {
            repeat_count = 0;
        }

        prev = lower;
        result += lower;
    }

    return result;
}

std::vector<Candidate> Transliterator::transliterate(std::string_view input) const {
    if (input.empty()) {
        return {};
    }

    // Stage 1: Normalize
    std::string normalized = normalize(input);

    if (dictionary_ && config_.use_dictionary) {
        auto hits = rule_engine_.search(normalized, dictionary_->trie(), config_.max_candidates);
        if (!hits.empty())
            return hits;
    }

    // Fall back to phonetic spellings for names and unknown words.
    auto skeletal_forms =
        rule_engine_.expand(normalized, std::min<size_t>(config_.max_expansions, 64));
    std::vector<Candidate> candidates;
    std::unordered_set<std::u32string> seen;
    for (auto& form : skeletal_forms) {
        if (candidates.size() >= config_.max_candidates)
            break;
        if (!form.empty() && seen.insert(form).second)
            candidates.push_back({std::move(form), 0, 0, false});
    }
    return candidates;
}

} // namespace laren::core
