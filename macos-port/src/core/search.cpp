#include "core/phone_weights.h"
#include "core/rule_engine.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace laren::core {
namespace {
double soften(double x) {
    return x < 12.0 ? x : 12.0 + (x - 12.0) * .28;
}

// The DA corpus often writes ة as ه and uses fewer hamzas. Count that
// spelling as evidence for the canonical word while keeping both candidates.
double prior(const dict::Trie& trie, uint32_t node, const std::u32string& word, uint32_t freq) {
    if (!trie.dialectEnabled())
        return .60 * std::log1p(freq);
    auto folded = word;
    for (auto& c : folded) {
        if (c == U'أ' || c == U'إ' || c == U'آ')
            c = U'ا';
        if (c == U'ة')
            c = U'ه';
        if (c == U'ى')
            c = U'ي';
    }
    const auto da = soften(trie.dialectLogCount(node));
    const auto alternate = folded == word ? da : soften(trie.dialectLogCount(folded));
    return trained::mix * std::log1p(freq) + trained::da * da + trained::folded * alternate +
           trained::length * word.size();
}

struct Path {
    std::u32string text;
    uint32_t node;
    double cost;
};

// Lower costs prefer plausible spellings. A short vowel is commonly unwritten,
// but a double vowel usually stands for a long vowel. Don't drop the initial one.
double penalty(std::string_view token, const std::u32string& value, size_t order, bool initial,
               bool final) {
    if (token == "8")
        return value == U"غ" ? 0 : 2.9;
    if (token == "2") {
        if (value == U"ق" || (initial && value == U"أ") || (final && value == U"ء"))
            return 0;
        return 0.6;
    }
    if (token == "a") {
        if (initial)
            return value == U"أ" || value == U"ا" ? 0 : 3.0;
        if (final) {
            if (value == U"ة" || value == U"ا")
                return 0;
            if (value == U"ى" || value == U"ه")
                return 0.35;
            return 1.15;
        }
        if (value.empty())
            return 0;
        if (value == U"ا")
            return 0.27;
        return 2.3;
    }
    if (token == "i" || token == "e" || token == "o" || token == "u") {
        if (initial)
            return value == U"ي" || value == U"و" ? 1.35 : 0;
        if (value.empty())
            return final ? 0.65 : 0;
        if (value == U"ي" || value == U"و")
            return final ? 0 : 0.44;
        return 2.5;
    }
    if (token == "k" && value == U"ق")
        return 2.5;
    return 0.52 * order;
}
} // namespace

std::vector<Candidate> RuleEngine::search(std::string_view input, const dict::Trie& trie,
                                          size_t limit) const {
    if (input.empty() || input.size() > 64 || !limit)
        return {};
    std::vector<std::vector<Path>> layers(input.size() + 1);
    layers[0].push_back({{}, 0, 0});
    std::vector<Candidate> hits;
    for (size_t pos = 0; pos <= input.size(); ++pos) {
        auto& paths = layers[pos];
        std::stable_sort(paths.begin(), paths.end(),
                         [](const Path& a, const Path& b) { return a.cost < b.cost; });
        // A node uniquely identifies its output prefix. Keep its cheapest path.
        std::unordered_set<uint32_t> seen;
        auto uniqueEnd = std::remove_if(paths.begin(), paths.end(),
                                        [&](const Path& p) { return !seen.insert(p.node).second; });
        paths.erase(uniqueEnd, paths.end());
        if (paths.size() > 160)
            paths.resize(160);
        if (paths.empty())
            continue;
        if (pos == input.size()) {
            for (const auto& p : paths) {
                if (auto freq = trie.frequency(p.node)) {
                    const double score = 100 + prior(trie, p.node, p.text, *freq) - p.cost;
                    hits.push_back({p.text, score, *freq, true});
                }
            }
            break;
        }
        auto advance = [&](size_t len, const std::u32string& value, double cost) {
            if (value.empty() && !pos)
                return;
            for (const auto& p : paths) {
                // A short stem plus a real ن is common in Egyptian words
                // such as كمان and زمان. Only try nunation after 3 letters.
                if (len == 2 && input.substr(pos) == "an" && p.text.size() < 3)
                    continue;
                uint32_t node = p.node;
                for (char32_t ch : value) {
                    node = trie.advance(node, ch);
                    if (node == UINT32_MAX)
                        break;
                }
                if (node != UINT32_MAX)
                    layers[pos + len].push_back({p.text + value, node, p.cost + cost});
            }
        };

        std::string_view rest = input.substr(pos);
        if (!pos && (rest.starts_with("el") || rest.starts_with("al")))
            advance(2, U"ال", -trained::article);

        size_t longest = 0;
        for (const auto& m : mappings_) {
            if (!rest.starts_with(m.latin))
                continue;
            auto len = m.latin.size();
            // Optional nunation is not a digraph. A real final noon (e.g.
            // 8al6an) must not pay the penalty for splitting a digraph.
            if (m.latin != "an")
                longest = std::max(longest, len);
            for (size_t i = 0; i < m.arabic.size(); ++i) {
                if (!m.allowed(m.arabic[i], !pos, pos + len == input.size()))
                    continue;
                const auto slot = pos == 0 ? 0 : pos + len == input.size() ? 2 : 1;
                double cost = trie.dialectEnabled() ? m.costs[i][slot]
                                                    : penalty(m.latin, m.arabic[i], i, pos == 0,
                                                              pos + len == input.size());
                advance(len, m.arabic[i], cost - (len < longest ? trained::split : 0));
            }
        }
    }
    std::stable_sort(hits.begin(), hits.end(),
                     [](const Candidate& a, const Candidate& b) { return a.score > b.score; });
    if (hits.size() > limit)
        hits.resize(limit);
    return hits;
}
} // namespace laren::core
