#include "dict/dictionary.h"
#include "util/unicode.h"
#include <fstream>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 3)
        return 2;
    laren::dict::Dictionary source, packed;
    if (!source.load_tsv(argv[1]) || !source.size() || !source.trie().writeIndex(argv[2]) ||
        !packed.loadIndex(argv[2]) || packed.size() != source.size())
        return 1;
    std::ifstream data(argv[1]);
    std::string line;
    size_t checked = 0;
    while (std::getline(data, line)) {
        auto sep = line.find('\t');
        if (sep == line.npos || line.front() == '#')
            continue;
        auto text = laren::util::utf8_to_utf32(line.substr(0, sep));
        if (source.lookup(text) != packed.lookup(text))
            return 1;
        ++checked;
    }
    std::cout << "Verified " << checked << " dictionary entries.\n";
    return checked != packed.size();
}
