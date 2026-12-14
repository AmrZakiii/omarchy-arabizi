// Ported for macOS CLI from Omarchy Arabizi (Laren 0.3.5 derivative).
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/personal.h"
#include "core/transliterator.h"
#include "dict/dictionary.h"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace laren::cli {

class CliEngine {
  public:
    explicit CliEngine(std::filesystem::path data_dir,
                       std::filesystem::path personal_path = {});

    // Returns top-ranked Light-mode candidates for a single Latin/digit token.
    std::vector<std::string> candidates(const std::string& token) const;

    // Returns the top-ranked Light-mode candidate for a single token.
    std::string bestCandidate(const std::string& token) const;

    // Transliterates arbitrary UTF-8 text (preserving whitespace, newlines,
    // non-Latin/Arabic text, and punctuation with Fcitx Light-mode rules).
    std::string transliterateText(std::string_view text) const;

    // Preferred explicit/variant/prefix spelling lookup (same as LarenEngine::preferred).
    std::u32string preferred(const std::string& normalized) const;

    // Suggest ranked Arabic strings (Light mode, same as LarenEngine::suggest).
    std::vector<std::string> suggest(const std::string& input) const;

    bool hasDictionary() const { return dictionary_ && dictionary_->size() > 0; }
    size_t dictionarySize() const { return dictionary_ ? dictionary_->size() : 0; }
    const std::filesystem::path& dataDir() const { return data_dir_; }

  private:
    std::filesystem::path data_dir_;
    core::PersonalWords personal_;
    std::shared_ptr<dict::Dictionary> dictionary_;
    core::Transliterator transliterator_;
    std::unordered_map<std::string, std::u32string> spellings_, variants_;

    void loadDictionary();
    void loadSpellings();
    bool canTeach(const std::string& token) const;
};

// Resolves data directory in priority order:
//   1. Explicit override (if non-empty)
//   2. Next to the executable (<exe_dir>, then <exe_dir>/data)
//   3. $ARABIZI_DATA
//   4. ~/.local/share/arabizi
std::filesystem::path resolveDataDir(const std::filesystem::path& explicit_dir = {});

// Resolves optional personal spellings file (read-only):
//   1. $ARABIZI_PERSONAL
//   2. $XDG_CONFIG_HOME/arabizi/personal.tsv or ~/.config/arabizi/personal.tsv
std::filesystem::path resolvePersonalPath();

} // namespace laren::cli
