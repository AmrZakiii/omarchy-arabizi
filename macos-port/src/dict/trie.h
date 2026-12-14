// Modified for Omarchy Arabizi on 2026-12-14 from Laren 0.3.5.
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "util/mmap_file.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace laren::dict {

// Sorted Arabic trie, either built in memory from TSV or read from a compact index.
class Trie {
  public:
    struct LookupResult {
        uint32_t frequency = 0;
        bool is_terminal = false;  // This node represents a complete word
        bool has_children = false; // There are words with this prefix
    };

    bool writeIndex(const std::string& path) const;
    bool loadIndex(const std::string& path);
    // Optional desktop dialect profile, matched to the exact trie at load time.
    bool dialectEnabled() const { return dialect_.is_open(); }
    double dialectLogCount(uint32_t id) const {
        return dialectEnabled() && id < count_ ? dialect_.data()[16 + id] / 12.0 : 0.0;
    }
    double dialectLogCount(const std::u32string& text) const {
        return dialectLogCount(find_node(text));
    }
    bool indexed() const { return image_.is_open(); }
    uint32_t advance(uint32_t id, char32_t ch) const;
    std::optional<uint32_t> frequency(uint32_t id) const;

    Trie();
    ~Trie();

    Trie(const Trie&) = delete;
    Trie& operator=(const Trie&) = delete;
    Trie(Trie&&) noexcept;
    Trie& operator=(Trie&&) noexcept;

    // Insert a word with its frequency
    void insert(const std::u32string& word, uint32_t frequency);

    // Look up exact word
    std::optional<uint32_t> lookup(const std::u32string& word) const;

    // Check if any word in the trie starts with this prefix
    bool has_prefix(const std::u32string& prefix) const;

    // Find all words matching this prefix, up to max_results
    struct PrefixMatch {
        std::u32string word;
        uint32_t frequency;
    };
    std::vector<PrefixMatch> prefix_search(const std::u32string& prefix,
                                           size_t max_results = 16) const;

    // Number of words stored
    size_t size() const { return word_count_; }

  private:
    struct Node {
        // Children indexed by char32_t. Using a sorted vector for
        // memory efficiency (Arabic has ~50 chars, not 65536).
        struct Child {
            char32_t ch;
            uint32_t node_index;
        };
        std::vector<Child> children;
        uint32_t frequency = 0;
        bool is_terminal = false;

        // Find child for character, returns node index or UINT32_MAX
        uint32_t find_child(char32_t ch) const;
    };

    std::vector<Node> nodes_;
    size_t word_count_ = 0;

    uint32_t get_or_create_child(uint32_t node_idx, char32_t ch);
    util::MmapFile image_, dialect_;
    uint32_t count_ = 0;
    uint32_t find_node(const std::u32string& prefix) const;

    void collect_words(uint32_t node_idx, std::u32string& current,
                       std::vector<PrefixMatch>& results, size_t max_results) const;
};

} // namespace laren::dict
