// Modified for Omarchy Arabizi on 2026-12-14 from Laren 0.3.5.
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/candidate.h"
#include "dict/trie.h"

#include <string>
#include <vector>

namespace laren::dict {

// Dictionary wraps a Trie and provides the interface used by the Transliterator.
class Dictionary {
  public:
    Dictionary() = default;
    const Trie& trie() const { return trie_; }
    bool loadIndex(const std::string& path) { return trie_.loadIndex(path); }

    // Load dictionary from a TSV file (word\tfrequency per line)
    bool load_tsv(const std::string& path);

    // Look up an exact Arabic word. Returns frequency or nullopt.
    std::optional<uint32_t> lookup(const std::u32string& word) const;

    // Check if any word starts with this prefix
    bool has_prefix(const std::u32string& prefix) const;

    // Find words matching a skeletal form
    std::vector<core::Candidate> find_candidates(const std::u32string& skeletal_form,
                                                 size_t max_results = 16) const;

    size_t size() const { return trie_.size(); }

  private:
    Trie trie_;
};

} // namespace laren::dict
