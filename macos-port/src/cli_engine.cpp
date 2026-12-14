// Ported for macOS CLI from Omarchy Arabizi (Laren 0.3.5 derivative).
// SPDX-License-Identifier: GPL-3.0-or-later

#include "cli_engine.h"

#include "core/digits.h"
#include "core/endings.h"
#include "util/unicode.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <vector>

#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace laren::cli {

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

std::filesystem::path executableDir() {
#ifdef __APPLE__
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    if (size > 0) {
        std::string buf(size, '\0');
        if (_NSGetExecutablePath(buf.data(), &size) == 0) {
            std::error_code ec;
            auto canon = std::filesystem::weakly_canonical(std::filesystem::path(buf.c_str()), ec);
            if (!ec)
                return canon.parent_path();
            return std::filesystem::path(buf.c_str()).parent_path();
        }
    }
#endif
    return {};
}

bool hasDictionaryFile(const std::filesystem::path& dir) {
    if (dir.empty())
        return false;
    std::error_code ec;
    return std::filesystem::is_regular_file(dir / "dictionary.tsv.idx", ec) ||
           std::filesystem::is_regular_file(dir / "dictionary.tsv", ec);
}

bool hasSeedFile(const std::filesystem::path& dir) {
    if (dir.empty())
        return false;
    std::error_code ec;
    return std::filesystem::is_regular_file(dir / "arabizi.tsv", ec) ||
           std::filesystem::is_regular_file(dir / "egyptian.tsv", ec);
}

bool isAsciiLetter(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool isAsciiDigit(unsigned char c) {
    return c >= '0' && c <= '9';
}

bool isJoinableParticle(std::string_view text) {
    return text == "ال" || text == "و" || text == "في ال" || text == "بال" ||
           text == "وال" || text == "عال" || text == "لل";
}

} // namespace

std::filesystem::path resolveDataDir(const std::filesystem::path& explicit_dir) {
    std::vector<std::filesystem::path> search;
    if (!explicit_dir.empty()) {
        search.push_back(explicit_dir);
    } else {
        auto exe_dir = executableDir();
        if (!exe_dir.empty()) {
            search.push_back(exe_dir);
            search.push_back(exe_dir / "data");
        }
        if (const char* env_data = std::getenv("ARABIZI_DATA"); env_data && *env_data) {
            search.emplace_back(env_data);
        }
        if (const char* home = std::getenv("HOME"); home && *home) {
            search.push_back(std::filesystem::path(home) / ".local/share/arabizi");
        }
    }

    for (const auto& dir : search) {
        if (hasDictionaryFile(dir))
            return dir;
    }
    for (const auto& dir : search) {
        if (hasSeedFile(dir))
            return dir;
    }
    return search.empty() ? std::filesystem::path{} : search.front();
}

std::filesystem::path resolvePersonalPath() {
    if (const char* env_personal = std::getenv("ARABIZI_PERSONAL");
        env_personal && *env_personal) {
        return std::filesystem::path(env_personal);
    }
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg && *xdg) {
        return std::filesystem::path(xdg) / "arabizi/personal.tsv";
    }
    if (const char* home = std::getenv("HOME"); home && *home) {
        return std::filesystem::path(home) / ".config/arabizi/personal.tsv";
    }
    return {};
}

CliEngine::CliEngine(std::filesystem::path data_dir, std::filesystem::path personal_path)
    : data_dir_(std::move(data_dir)), personal_(std::move(personal_path)) {
    loadDictionary();
    loadSpellings();
}

void CliEngine::loadDictionary() {
    dictionary_ = std::make_shared<dict::Dictionary>();
    if (data_dir_.empty())
        return;

    std::error_code ec;
    const auto dict_path = data_dir_ / "dictionary.tsv";
    const auto idx_path = data_dir_ / "dictionary.tsv.idx";
    const auto user_dict_path = data_dir_ / "user_dictionary.tsv";

    const bool has_dict = std::filesystem::is_regular_file(dict_path, ec);
    ec.clear();
    const bool has_idx = std::filesystem::is_regular_file(idx_path, ec);
    ec.clear();
    const bool has_user = std::filesystem::is_regular_file(user_dict_path, ec);
    ec.clear();

    bool fresh = false;
    if (has_idx && !has_user) {
        if (!has_dict) {
            fresh = true;
        } else {
            auto idx_time = std::filesystem::last_write_time(idx_path, ec);
            bool ok1 = !ec;
            ec.clear();
            auto dict_time = std::filesystem::last_write_time(dict_path, ec);
            bool ok2 = !ec;
            fresh = ok1 && ok2 && dict_time <= idx_time;
        }
    }

    if (!fresh || !dictionary_->loadIndex(idx_path.string())) {
        if (has_dict)
            dictionary_->load_tsv(dict_path.string());
    }
    if (has_user) {
        dictionary_->load_tsv(user_dict_path.string());
    }

    core::Transliterator::Config config;
    config.max_candidates = 8;
    config.max_expansions = 4096;
    config.use_dictionary = (dictionary_->size() > 0);
    transliterator_ = core::Transliterator(config);
    transliterator_.set_dictionary(dictionary_);
}

void CliEngine::loadSpellings() {
    personal_.reload();
    spellings_.clear();
    variants_.clear();
    if (data_dir_.empty())
        return;

    for (const auto& name : {"egyptian.tsv", "arabizi.tsv"}) {
        std::ifstream file(data_dir_ / name);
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
                // Ignore incomplete lines.
            }
        }
    }

    for (const auto& [key, word] : spellings_) {
        if (key.size() < 3 || word == U"=")
            continue;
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

std::u32string CliEngine::preferred(const std::string& normalized) const {
    const auto lookup = [this](const std::string& token) -> std::u32string {
        auto it = spellings_.find(token);
        if (it != spellings_.end())
            return it->second;
        if (token.size() >= 4 && token.back() == token[token.size() - 2]) {
            auto shortWord = spellings_.find(token.substr(0, token.size() - 1));
            if (shortWord != spellings_.end() && shortWord->second != U"=")
                return shortWord->second;
        }
        auto alt = variants_.find(token);
        if (alt == variants_.end())
            alt = variants_.find(fold(token));
        return alt == variants_.end() ? U"" : alt->second;
    };
    auto word = lookup(normalized);
    if (!word.empty())
        return word;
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

std::vector<std::string> CliEngine::suggest(const std::string& input) const {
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
    // alternative preserves the independently attested stem.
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

    const bool hasDigitMatch =
        digits && std::any_of(words.begin(), words.end(), [&](const auto& c) {
            return core::matchesDigits(normalized, c.arabic);
        });

    for (const auto& c : words) {
        if (hasDigitMatch && !core::matchesDigits(normalized, c.arabic))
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
    }
    return out;
}

bool CliEngine::canTeach(const std::string& token) const {
    return !core::PersonalWords::key(token).empty() &&
           (!core::looksLikeIdentifier(token) || !personal_.get(token).empty() ||
            !preferred(core::Transliterator::normalize(token)).empty());
}

std::vector<std::string> CliEngine::candidates(const std::string& token) const {
    std::vector<std::string> choices;
    if (token.empty())
        return choices;

    if (token.find_first_not_of("0123456789") == std::string::npos ||
        (core::looksLikeIdentifier(token) && !canTeach(token))) {
        choices.push_back(token);
        return choices;
    }

    auto first = personal_.get(token);
    if (!first.empty())
        choices.push_back(first == "=" ? token : std::move(first));

    for (auto& s : suggest(token)) {
        if (!s.empty() && std::find(choices.begin(), choices.end(), s) == choices.end()) {
            choices.push_back(std::move(s));
        }
        if (choices.size() == 3)
            break;
    }

    if (std::find(choices.begin(), choices.end(), token) == choices.end()) {
        choices.push_back(token);
    }
    return choices;
}

std::string CliEngine::bestCandidate(const std::string& token) const {
    auto choices = candidates(token);
    return choices.empty() ? token : choices.front();
}

std::string CliEngine::transliterateText(std::string_view text) const {
    std::string out;
    out.reserve(text.size() * 2);

    const size_t n = text.size();
    size_t i = 0;

    while (i < n) {
        unsigned char c = static_cast<unsigned char>(text[i]);

        if (isAsciiLetter(c) || isAsciiDigit(c)) {
            const bool preceded_by_quote = (i > 0 && text[i - 1] == '\'');
            std::string buf;
            while (i < n) {
                unsigned char ch = static_cast<unsigned char>(text[i]);
                if (isAsciiLetter(ch) || isAsciiDigit(ch)) {
                    if (buf.size() >= 64) {
                        out += bestCandidate(buf);
                        buf.clear();
                    }
                    buf.push_back(static_cast<char>(ch));
                    ++i;
                } else if (ch == '\'' && !buf.empty()) {
                    bool followed_by_alnum =
                        (i + 1 < n) &&
                        (isAsciiLetter(static_cast<unsigned char>(text[i + 1])) ||
                         isAsciiDigit(static_cast<unsigned char>(text[i + 1])));
                    // Close single-quoted tokens like 'salam' instead of swallowing the quote.
                    if (preceded_by_quote && !followed_by_alnum)
                        break;
                    if (buf.size() >= 64) {
                        out += bestCandidate(buf);
                        buf.clear();
                    }
                    buf.push_back('\'');
                    ++i;
                } else {
                    break;
                }
            }

            std::string converted = bestCandidate(buf);
            out += converted;

            // Join short particles when followed by a single space and a word
            // (e.g. "el 5eir" -> "الخير", "w enta" -> "وأنت", "el file" -> "الfile").
            if (isJoinableParticle(converted) && i < n && text[i] == ' ' && i + 1 < n) {
                unsigned char next = static_cast<unsigned char>(text[i + 1]);
                if (isAsciiLetter(next) || isAsciiDigit(next) || next >= 0x80) {
                    ++i; // consume the single separating space
                }
            }
            continue;
        }

        // Arabic punctuation mapping matching Fcitx LarenState.
        if (c == '?') {
            out += "؟";
            ++i;
        } else if (c == ',') {
            out += "،";
            ++i;
        } else if (c == ';') {
            out += "؛";
            ++i;
        } else {
            // Preserve whitespace, newlines, other punctuation, and all non-ASCII
            // UTF-8 sequences (including existing Arabic script) verbatim.
            out.push_back(static_cast<char>(c));
            ++i;
        }
    }

    return out;
}

} // namespace laren::cli
