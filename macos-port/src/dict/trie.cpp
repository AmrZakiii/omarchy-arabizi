// Modified for Omarchy Arabizi on 2026-12-14 from Laren 0.3.5.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dict/trie.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace laren::dict {

Trie::Trie() {
    // Node 0 is root
    nodes_.emplace_back();
}

Trie::~Trie() = default;

Trie::Trie(Trie&&) noexcept = default;
Trie& Trie::operator=(Trie&&) noexcept = default;

uint32_t Trie::Node::find_child(char32_t ch) const {
    // Binary search since children are sorted
    auto it = std::lower_bound(children.begin(), children.end(), ch,
                               [](const Child& child, char32_t c) { return child.ch < c; });

    if (it != children.end() && it->ch == ch) {
        return it->node_index;
    }
    return UINT32_MAX;
}

uint32_t Trie::get_or_create_child(uint32_t node_idx, char32_t ch) {
    auto& node = nodes_[node_idx];

    auto it = std::lower_bound(node.children.begin(), node.children.end(), ch,
                               [](const Node::Child& child, char32_t c) { return child.ch < c; });

    if (it != node.children.end() && it->ch == ch) {
        return it->node_index;
    }

    uint32_t new_idx = static_cast<uint32_t>(nodes_.size());
    nodes_.emplace_back();

    // Re-fetch reference since emplace_back may have reallocated
    auto& node_ref = nodes_[node_idx];
    auto insert_it =
        std::lower_bound(node_ref.children.begin(), node_ref.children.end(), ch,
                         [](const Node::Child& child, char32_t c) { return child.ch < c; });
    node_ref.children.insert(insert_it, Node::Child{ch, new_idx});

    return new_idx;
}

void Trie::insert(const std::u32string& word, uint32_t frequency) {
    if (indexed())
        throw std::logic_error("read-only trie");
    uint32_t current = 0; // root
    for (char32_t ch : word) {
        current = get_or_create_child(current, ch);
    }

    if (!nodes_[current].is_terminal) {
        word_count_++;
    }
    nodes_[current].is_terminal = true;
    nodes_[current].frequency = frequency;
}

// A breadth-first trie. The children of i occupy [nodes[i].begin,
// nodes[i+1].begin). The extra sentinel makes every node eight bytes.
namespace {
struct Header {
    uint64_t signature;
    uint32_t count, words;
};
constexpr uint64_t signature = 0x325249544e52414cULL;
struct Arc {
    uint32_t begin;
    uint16_t ch, freq;
};
static_assert(sizeof(Arc) == 8 && sizeof(Header) == 16);
const Arc* arcs(const util::MmapFile& file) {
    return reinterpret_cast<const Arc*>(file.data() + sizeof(Header));
}
} // namespace

bool Trie::writeIndex(const std::string& path) const {
    if (image_.is_open() || nodes_.size() >= UINT32_MAX)
        return false;
    std::ofstream out(path, std::ios::binary);
    const Header header{signature, static_cast<uint32_t>(nodes_.size()),
                        static_cast<uint32_t>(size())};
    out.write(reinterpret_cast<const char*>(&header), sizeof(header));
    std::vector<Node::Child> queue{{0, 0}};
    queue.reserve(nodes_.size());
    for (size_t i = 0; i <= nodes_.size(); ++i) {
        Arc a{static_cast<uint32_t>(queue.size()), 0, 0};
        if (i < nodes_.size()) {
            auto [ch, index] = queue.at(i);
            const auto& n = nodes_[index];
            if (ch > UINT16_MAX || n.frequency > UINT16_MAX || (n.is_terminal && !n.frequency))
                return false;
            a.ch = static_cast<uint16_t>(ch);
            a.freq = static_cast<uint16_t>(n.frequency);
            queue.insert(queue.end(), n.children.begin(), n.children.end());
        }
        out.write(reinterpret_cast<const char*>(&a), sizeof(a));
    }
    out.close();
    return out.good();
}

bool Trie::loadIndex(const std::string& path) {
    util::MmapFile file;
    if (size() || !file.open(path) || file.size() < sizeof(Header))
        return false;
    const auto& h = *file.as<Header>();
    if (h.signature != signature || h.count == 0 || h.words > h.count ||
        sizeof(Header) + (size_t(h.count) + 1) * sizeof(Arc) != file.size())
        return false;
    const auto* a = arcs(file);
    if (a[0].begin != 1 || a[h.count].begin != h.count)
        return false;
    // Reject bad offsets, cycles and unordered siblings before looking anything up.
    uint32_t terminals = 0;
    uint64_t indexId = 0xcbf29ce484222325ULL;
    for (uint32_t i = 0; i < h.count; ++i) {
        const auto start = a[i].begin, end = a[i + 1].begin;
        if (start <= i || start > end || end > h.count)
            return false;
        for (uint32_t j = start + 1; j < end; ++j)
            if (a[j - 1].ch >= a[j].ch)
                return false;
        terminals += (a[i].freq != 0);
        indexId = (indexId ^ (uint64_t(a[i].begin) << 32 | uint64_t(a[i].ch) << 16 | a[i].freq)) *
                  1099511628211ULL;
    }
    if (terminals != h.words)
        return false;
    word_count_ = h.words;
    count_ = h.count;
    // An older index or a missing/mismatched companion still works offline.
    util::MmapFile profile;
    if (profile.open(path + ".da") && profile.size() == size_t(h.count) + 16 &&
        std::memcmp(profile.data(), "LARDA001", 8) == 0 &&
        std::memcmp(profile.data() + 8, &indexId, 8) == 0)
        dialect_ = std::move(profile);
    image_ = std::move(file);
    return true;
}

uint32_t Trie::advance(uint32_t id, char32_t ch) const {
    if (!image_.is_open())
        return id < nodes_.size() ? nodes_[id].find_child(ch) : UINT32_MAX;
    if (id >= count_)
        return UINT32_MAX;
    auto* a = arcs(image_);
    auto* end = a + a[id + 1].begin;
    auto* it = std::lower_bound(a + a[id].begin, end, ch,
                                [](const Arc& entry, char32_t key) { return entry.ch < key; });
    return it != end && it->ch == ch ? static_cast<uint32_t>(it - a) : UINT32_MAX;
}

std::optional<uint32_t> Trie::frequency(uint32_t id) const {
    if (image_.is_open()) {
        if (id < count_ && arcs(image_)[id].freq)
            return arcs(image_)[id].freq;
    } else if (id < nodes_.size() && nodes_[id].is_terminal) {
        return nodes_[id].frequency;
    }
    return std::nullopt;
}

std::optional<uint32_t> Trie::lookup(const std::u32string& word) const {
    return frequency(find_node(word));
}

bool Trie::has_prefix(const std::u32string& prefix) const {
    return find_node(prefix) != UINT32_MAX;
}

uint32_t Trie::find_node(const std::u32string& prefix) const {
    uint32_t index = 0;
    for (char32_t ch : prefix) {
        index = advance(index, ch);
        if (index == UINT32_MAX)
            break;
    }
    return index;
}

std::vector<Trie::PrefixMatch> Trie::prefix_search(const std::u32string& prefix,
                                                   size_t max_results) const {

    std::vector<PrefixMatch> results;
    auto node_idx = find_node(prefix);
    if (node_idx == UINT32_MAX)
        return results;

    std::u32string current = prefix;
    collect_words(node_idx, current, results, max_results);

    // Sort by frequency descending
    std::sort(results.begin(), results.end(),
              [](const PrefixMatch& a, const PrefixMatch& b) { return a.frequency > b.frequency; });

    if (results.size() > max_results) {
        results.resize(max_results);
    }

    return results;
}

void Trie::collect_words(uint32_t node_idx, std::u32string& current,
                         std::vector<PrefixMatch>& results, size_t max_results) const {
    if (results.size() >= max_results * 2) { // collect extra, then sort+trim
        return;
    }

    if (auto freq = frequency(node_idx))
        results.push_back({current, *freq});
    if (indexed()) {
        auto* a = arcs(image_);
        for (auto i = a[node_idx].begin; i < a[node_idx + 1].begin; ++i) {
            current.push_back(a[i].ch);
            collect_words(i, current, results, max_results);
            current.pop_back();
        }
        return;
    }
    const auto& node = nodes_[node_idx];
    for (const auto& child : node.children) {
        current.push_back(child.ch);
        collect_words(child.node_index, current, results, max_results);
        current.pop_back();
    }
}

} // namespace laren::dict
