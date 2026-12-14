// Read a Laren v2 trie and the CAMeL DA word counts. Output is a sidecar with one
// quantized log count per trie node. Unused prefixes take one byte too.
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

struct Header {
    uint64_t magic;
    uint32_t nodes, words;
};
struct Arc {
    uint32_t start;
    uint16_t code, frequency;
};
static_assert(sizeof(Arc) == 8 && sizeof(Header) == 16);

int main(int argc, char** argv) {
    if (argc != 3)
        return 2;
    std::ifstream file(argv[1], std::ios::binary);
    Header h{};
    if (!file.read((char*)&h, sizeof(h)) || h.magic != 0x325249544e52414cULL || h.nodes == 0 ||
        h.nodes > 16000000 || h.nodes < h.words)
        return 2;
    std::vector<Arc> trie(h.nodes + 1);
    if (!file.read((char*)trie.data(), trie.size() * sizeof(Arc)))
        return 2;
    uint64_t indexId = 0xcbf29ce484222325ULL;
    for (uint32_t i = 0; i < h.nodes; i++) {
        if (trie[i].start <= i || trie[i].start > trie[i + 1].start || trie[i + 1].start > h.nodes)
            return 2;
        indexId = (indexId ^ (uint64_t(trie[i].start) << 32 | uint64_t(trie[i].code) << 16 |
                              trie[i].frequency)) *
                  1099511628211ULL;
    }
    std::vector<unsigned char> rank(h.nodes);
    uint64_t hits = 0, rows = 0;
    std::string line;
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    while (std::getline(std::cin, line)) {
        ++rows;
        auto sep = line.find('\t');
        if (sep == std::string::npos || sep % 2 || !sep)
            continue;
        uint32_t id = 0;
        for (size_t i = 0; i < sep; i += 2) {
            unsigned a = static_cast<uint8_t>(line[i]), b = static_cast<uint8_t>(line[i + 1]);
            if ((a != 0xd8 && a != 0xd9) || (b & 0xc0) != 0x80) {
                id = 0;
                break;
            }
            auto cp = ((a & 31) << 6) | (b & 63);
            const auto end = trie.begin() + trie[id + 1].start;
            auto it = std::lower_bound(trie.begin() + trie[id].start, end, cp,
                                       [](const Arc& arc, unsigned c) { return arc.code < c; });
            if (it == end || it->code != cp) {
                id = 0;
                break;
            }
            id = it - trie.begin();
        }
        if (!id || !trie[id].frequency)
            continue;
        unsigned freq = 0;
        if (std::from_chars(line.data() + sep + 1, line.data() + line.size(), freq).ec !=
                std::errc{} ||
            !freq)
            continue;
        rank[id] = static_cast<unsigned char>(std::min(255L, std::lround(12.0 * std::log1p(freq))));
        ++hits;
    }
    if (rows < 6000000 || hits < 500000 || std::cin.bad())
        return 3;
    std::ofstream out(argv[2], std::ios::binary);
    out.write("LARDA001", 8);
    out.write((char*)&indexId, 8);
    out.write((char*)rank.data(), rank.size());
    out.close();
    std::cout << hits << " aligned dialect counts, " << rows << " source rows, " << rank.size()
              << " nodes\n";
    return !out.good();
}
