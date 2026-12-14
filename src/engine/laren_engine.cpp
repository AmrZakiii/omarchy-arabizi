// Modified for Omarchy Arabizi on 2026-12-14 from Laren 0.3.5.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "engine/laren_engine.h"

#include <fcitx-utils/standardpaths.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputpanel.h>

#include "core/digits.h"
#include "core/endings.h"
#include "util/unicode.h"
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace laren::engine {

LarenEngine::LarenEngine(fcitx::Instance* instance)
    : instance_(instance),
      personal_(fcitx::StandardPaths::global().userDirectory(fcitx::StandardPathsType::PkgConfig) /
                "arabizi/personal.tsv"),
      factory_(
          [this](fcitx::InputContext& ic) -> LarenState* { return new LarenState(this, &ic); }) {

    loadDictionary();
    loadEmoji();
    loadSpellings();

    instance->inputContextManager().registerProperty("arabiziState", &factory_);
    auto dismiss = [this](fcitx::InputContextEvent& event) {
        if (auto* state = event.inputContext()->propertyFor(&factory_))
            state->dismissEditor();
    };
    focusOut_ = instance->watchEvent<fcitx::EventType::InputContextFocusOut>(
        fcitx::EventWatcherPhase::PreInputMethod, dismiss);
    flagsChanged_ = instance->watchEvent<fcitx::EventType::InputContextCapabilityChanged>(
        fcitx::EventWatcherPhase::PreInputMethod, dismiss);
}

void LarenEngine::loadDictionary() {
    dictionary_ = std::make_shared<dict::Dictionary>();

    const auto& paths = fcitx::StandardPaths::global();
    using Type = fcitx::StandardPathsType;
    auto dict_path = paths.locate(Type::PkgData, "arabizi/dictionary.tsv").string();
    auto user_dict_path = paths.locate(Type::PkgData, "arabizi/user_dictionary.tsv").string();
    // Keep TSV compatibility, including optional user dictionary overlays.
    std::error_code error;
    const auto index = dict_path + ".idx";
    auto indexTime = std::filesystem::last_write_time(index, error);
    bool fresh =
        !error && std::filesystem::last_write_time(dict_path, error) <= indexTime && !error;
    if (!user_dict_path.empty() || !fresh || !dictionary_->loadIndex(index)) {
        dictionary_->load_tsv(dict_path);
    }

    if (!user_dict_path.empty()) {
        dictionary_->load_tsv(user_dict_path);
    }

    core::Transliterator::Config config;
    config.max_candidates = 8;
    config.max_expansions = 4096;
    config.use_dictionary = (dictionary_->size() > 0);
    transliterator_ = core::Transliterator(config);
    transliterator_.set_dictionary(dictionary_);
}

void LarenEngine::keyEvent(const fcitx::InputMethodEntry& /*entry*/, fcitx::KeyEvent& keyEvent) {
    auto* ic = keyEvent.inputContext();
    auto* state = ic->propertyFor(&factory_);

    if (state->processKey(keyEvent)) {
        keyEvent.filterAndAccept();
    }
}

void LarenEngine::activate(const fcitx::InputMethodEntry& /*entry*/,
                           fcitx::InputContextEvent& event) {
    auto* ic = event.inputContext();
    auto* state = ic->propertyFor(&factory_);
    predictor_.warm();
    state->reset();
}

void LarenEngine::deactivate(const fcitx::InputMethodEntry& /*entry*/,
                             fcitx::InputContextEvent& event) {
    auto* ic = event.inputContext();
    auto* state = ic->propertyFor(&factory_);
    if (event.type() == fcitx::EventType::InputContextSwitchInputMethod &&
        static_cast<fcitx::InputContextSwitchInputMethodEvent&>(event).reason() !=
            fcitx::InputMethodSwitchedReason::CapabilityChanged)
        state->finishSwitch();
    else
        state->reset();
}

void LarenEngine::reset(const fcitx::InputMethodEntry& /*entry*/, fcitx::InputContextEvent& event) {
    auto* ic = event.inputContext();
    auto* state = ic->propertyFor(&factory_);
    state->reset();
}

void LarenEngine::loadEmoji() {
    const auto& paths = fcitx::StandardPaths::global();
    emoji_map_.load_tsv(
        paths.locate(fcitx::StandardPathsType::PkgData, "arabizi/emoji.tsv").string());
}

// Static spelling preferences only. Do not save or learn from typed text.
namespace {
// Recognize stretched spellings without losing distinctions such as men/meen.
std::string fold(const std::string& word) {
    std::string single;
    for (char c : word)
        if (single.empty() || c != single.back())
            single.push_back(c);
    std::string key;
    for (size_t i = 0; i < single.size(); ++i) {
        char ch = single[i];
        auto pair = std::string_view(single).substr(i, 2);
        if (pair == "sh") {
            ch = '4';
            ++i;
        }
        if (pair == "gh" || pair == "3'") {
            ch = '8';
            ++i;
        }
        if (pair == "kh" || pair == "7'") {
            ch = '5';
            ++i;
        }
        key.push_back(ch);
    }
    return key;
}

void replaceAll(std::string& key, std::string_view from, std::string_view to) {
    for (auto i = key.find(from); i != key.npos; i = key.find(from, i + to.size()))
        key.replace(i, from.size(), to);
}
} // namespace

void LarenEngine::loadSpellings() {
    personal_.reload();
    auto& paths = fcitx::StandardPaths::global();
    using Type = fcitx::StandardPathsType;
    spellings_.clear();
    variants_.clear();
    for (const auto& path : {paths.locate(Type::PkgData, "arabizi/egyptian.tsv"),
                             paths.locate(Type::PkgData, "arabizi/arabizi.tsv")}) {
        std::ifstream file(path);
        std::string line;
        while (std::getline(file, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            auto sep = line.find('\t');
            if (!sep || sep == std::string::npos || sep + 1 == line.size() || line.front() == '#' ||
                line.size() > 512)
                continue;
            auto spelling = core::Transliterator::normalize(line.substr(0, sep));
            try {
                auto word = util::utf8_to_utf32(line.substr(sep + 1));
                if (word == U"=" || std::all_of(word.begin(), word.end(), [](char32_t ch) {
                        return ch == U' ' || (ch >= U'ء' && ch <= U'ْ');
                    }))
                    spellings_[spelling] = std::move(word);
            } catch (const std::invalid_argument&) {
                // Ignore incomplete lines in the user-editable file.
            }
        }
    }
    for (const auto& [key, word] : spellings_) {
        if (key.size() < 3 || word == U"=")
            continue;
        // An ambiguous derived key gets no preference. Exact entries always win.
        auto add = [&word, this](const std::string& alt) {
            auto [it, inserted] = variants_.try_emplace(alt, word);
            if (!inserted && it->second != word)
                it->second.clear();
        };
        auto folded = fold(key);
        if (folded.size() >= 3)
            add(folded);
        if (key.size() < 4)
            continue;
        auto alias = [&](std::string_view from, std::string_view to) {
            if (key.find(from) == key.npos)
                return;
            auto alt = key;
            replaceAll(alt, from, to);
            add(alt);
        };
        if (word.find(U'ق') != word.npos) {
            if (std::count(key.begin(), key.end(), '2') ==
                std::count(word.begin(), word.end(), U'ق'))
                alias("2", "q");
            alias("q", "2");
        }
        if (word.find(U'ح') != word.npos)
            alias("7", "h");
        if (word.starts_with(U"ال") && key.starts_with("el"))
            add("al" + key.substr(2));
        if (word.ends_with(U"ي")) {
            if (key.ends_with('i'))
                add(key.substr(0, key.size() - 1) + 'y');
            if (key.ends_with('y'))
                add(key.substr(0, key.size() - 1) + 'i');
        }
        alias("ee", "ii");
        alias("oo", "ou");
        alias("ou", "oo");
    }
}

std::u32string LarenEngine::preferred(const std::string& normalized) const {
    const auto lookup = [this](const std::string& token) -> std::u32string {
        auto it = spellings_.find(token);
        if (it != spellings_.end())
            return it->second;
        if (token.size() >= 4 && token.back() == token[token.size() - 2]) {
            auto shortWord = spellings_.find(token.substr(0, token.size() - 1));
            if (shortWord != spellings_.end() && shortWord->second != U"=")
                return shortWord->second;
        }
        // Check direct aliases first, then variations containing repeated letters.
        auto alt = variants_.find(token);
        if (alt == variants_.end())
            alt = variants_.find(fold(token));
        return alt == variants_.end() ? U"" : alt->second;
    };
    auto word = lookup(normalized);
    if (!word.empty())
        return word;
    // Prefer a recognized whole word over any analysis with an attached article.
    if (normalized.starts_with("w") && normalized.size() >= 5) {
        auto tail = lookup(normalized.substr(1));
        if (!tail.empty() && tail != U"=")
            return U"و" + tail;
    }
    static constexpr std::pair<std::string_view, std::u32string_view> prefixes[] = {
        {"wel", U"وال"}, {"fel", U"في ال"}, {"fil", U"في ال"}, {"bel", U"بال"}, {"bil", U"بال"},
        {"lel", U"لل"},  {"lil", U"لل"},    {"3al", U"عال"},   {"el", U"ال"},   {"al", U"ال"}};
    for (auto [latin, arabic] : prefixes) {
        if (normalized.size() < latin.size() + 3 || !normalized.starts_with(latin))
            continue;
        auto stem = lookup(normalized.substr(latin.size()));
        if (stem.size() >= 2 && !stem.starts_with(U"ال") && stem.find(U' ') == stem.npos)
            return std::u32string(arabic) + stem;
    }
    return {};
}

std::vector<std::string> LarenEngine::suggest(const std::string& input) const {
    std::vector<std::string> out;
    auto normalized = core::Transliterator::normalize(input);
    auto pin = preferred(normalized);
    if (pin == U"=")
        out.push_back(input);
    else if (!pin.empty())
        out.push_back(util::utf32_to_utf8(pin));
    auto forms = core::recipientForms(normalized);
    if (!forms.empty()) {
        for (const auto& form : forms) {
            if (form != pin)
                out.push_back(util::utf32_to_utf8(form));
            if (out.size() == 3)
                break;
        }
        return out;
    }
    // Avoid padding reliable suggestions with improbable dictionary forms.
    // Keep alternatives that differ in hamza or final ya, even when rare.
    auto basic = [](std::u32string text) {
        for (auto& c : text) {
            if (c == U'أ' || c == U'إ' || c == U'آ')
                c = U'ا';
            if (c == U'ى')
                c = U'ي';
        }
        return text;
    };
    const size_t maxChoices = input.size() > 16 ? 1 : input.size() > 10 ? 2 : 3;
    if (input.size() > 24 && pin.empty())
        return {input};
    if (out.size() >= maxChoices)
        return out;
    auto words = transliterator_.transliterate(input);
    const bool digits = normalized.find_first_of("23456789") != normalized.npos;
    const bool exact = !words.empty() && words[0].exact_match;

    // A short medial e is often omitted, e.g. we7shteny and w7shtny.
    // Break very close ties only if the reduced spelling is in the lexicon
    // and its result was already reachable for the full input.
    if (pin.empty() && exact && words.size() > 1 && normalized.size() >= 5 &&
        words[0].score - words[1].score < .75) {
        std::string reduced;
        for (size_t i = 0; i < normalized.size(); ++i) {
            if (normalized[i] == 'e' && i && i + 1 < normalized.size() &&
                normalized[i - 1] != 'e' && normalized[i + 1] != 'e')
                continue;
            reduced += normalized[i];
        }
        auto known = spellings_.find(reduced);
        if (known != spellings_.end()) {
            auto alt = std::find_if(words.begin(), words.end(), [&](const auto& c) {
                return c.arabic == known->second && words[0].score - c.score < .75;
            });
            if (alt != words.end())
                std::rotate(words.begin(), alt, alt + 1);
        }
    }

    // With an attached object or possessive suffix, check that a close
    // alternative preserves the independently attested stem. This only
    // reorders existing dictionary words. Never invent a suffix expansion.
    if (pin.empty() && exact && words.size() > 1 && normalized.size() >= 6 &&
        words[0].score - words[1].score <= 1.75) {
        static constexpr std::pair<std::string_view, std::u32string_view> endings[] = {
            {"hom", U"هم"}, {"hum", U"هم"}, {"ny", U"ني"}, {"ni", U"ني"},
            {"ha", U"ها"},  {"na", U"نا"},  {"ly", U"لي"}, {"li", U"لي"}};
        for (const auto& [latin, arabic] : endings) {
            if (!normalized.ends_with(latin))
                continue;
            auto base = normalized.substr(0, normalized.size() - latin.size());
            if (base.size() < 4)
                break;
            auto roots = transliterator_.transliterate(base);
            if (roots.empty() || !roots[0].exact_match || roots[0].arabic.size() < 3 ||
                (roots[0].frequency < 3 && roots.size() > 1 &&
                 roots[0].score - roots[1].score < 2.0))
                break;
            auto whole = roots[0].arabic;
            whole += arabic;
            auto match = std::find_if(words.begin(), words.end(), [&](const auto& candidate) {
                return candidate.arabic == whole && words[0].score - candidate.score <= 1.75;
            });
            if (match != words.end())
                std::rotate(words.begin(), match, match + 1);
            break;
        }
    }

    const bool weak = !exact || (words[0].frequency <= 1 && words[0].score < 119.);
    const bool uncertain = words.size() > 1 && words[0].score - words[1].score < 3.5;
    std::u32string learned;
    bool lead = false;
    if (pin.empty() && normalized.size() >= 4 && normalized.size() <= 24 &&
        (digits || weak || uncertain) && personal_.get(input).empty()) {
        learned = predictor_.predict(core::modelSpelling(normalized));
        // Reject clipped, prefixed or incompatible guesses. A fixed initial
        // consonant must survive even in a word the dictionary barely knows.
        if (!learned.empty() &&
            (!core::matchesDigits(normalized, learned) || learned.size() * 3 < normalized.size() ||
             (exact && std::string_view("bfglmnrw").find(normalized.front()) != normalized.npos &&
              learned.front() != words[0].arabic.front())))
            learned.clear();
        if (!learned.empty()) {
            auto match = std::find_if(words.begin(), words.end(),
                                      [&](const auto& c) { return c.arabic == learned; });
            // Give a verified dictionary spelling precedence over an alternate
            // hamza. In ordinary words the model can break a close tie. Allow
            // more latitude when digits or a rare inflection cause ambiguity.
            const double margin = digits || weak || normalized.size() >= 6 ? 3.5 : .5;
            const bool close = match != words.end() && words[0].score - match->score <= margin;
            const bool distinct =
                !exact || words[0].frequency <= 2 || basic(words[0].arabic) != basic(learned);
            lead =
                distinct && (weak || close || !core::matchesDigits(normalized, words[0].arabic) ||
                             (match == words.end() && digits && normalized.size() >= 6 &&
                              words[0].frequency <= 2 && words[0].score < 119.));
            if (lead)
                out.push_back(util::utf32_to_utf8(learned));
            if (out.size() >= maxChoices)
                return out;
        }
    }
    const bool hasDigitMatch =
        digits && std::any_of(words.begin(), words.end(), [&](const auto& c) {
            return core::matchesDigits(normalized, c.arabic);
        });
    for (const auto& c : words) {
        if (hasDigitMatch && !core::matchesDigits(normalized, c.arabic))
            continue;
        if (!learned.empty() && c.arabic == learned && lead)
            continue;
        if (!c.exact_match && (!pin.empty() || words.front().exact_match))
            break;
        if (pin == c.arabic)
            continue;
        if (!out.empty() && pin != U"=" && c.frequency <= 1 &&
            (!pin.empty() || words.front().frequency > 1) &&
            basic(pin.empty() ? words.front().arabic : pin) != basic(c.arabic))
            continue;
        auto proposed = util::utf32_to_utf8(c.arabic);
        if (std::find(out.begin(), out.end(), proposed) == out.end())
            out.push_back(std::move(proposed));
        if (out.size() >= maxChoices)
            break;
        if (!lead && !learned.empty() && c.arabic != learned && out.size() == 1)
            out.push_back(util::utf32_to_utf8(learned));
        if (out.size() >= maxChoices)
            break;
    }
    return out;
}

} // namespace laren::engine

FCITX_ADDON_FACTORY(laren::engine::LarenEngineFactory);
