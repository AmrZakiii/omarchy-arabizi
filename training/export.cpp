// Export the actual engine's phonetic candidates for fitting, including raw priors.
// Does not open the user's spelling files or require an input service.
#include "core/transliterator.h"
#include "util/unicode.h"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
namespace laren::core {
struct TrainingRules {
    static void dump(const char* path) {
        const RuleEngine rules;
        std::ofstream f(path);
        for (const auto& r : rules.mappings_) {
            f << r.latin;
            for (const auto& v : r.arabic)
                f << '\t' << util::utf32_to_utf8(v);
            f << '\n';
        }
    }
};
} // namespace laren::core
using namespace laren;
int main(int argc, char** argv) {
    if (argc != 3)
        return 1;
    dict::Dictionary dict;
    if (!dict.loadIndex(argv[1]) || !dict.trie().dialectEnabled())
        return 2;
    core::TrainingRules::dump(argv[2]);
    core::RuleEngine rules;
    std::string line;
    std::cout << std::setprecision(10);
    while (std::getline(std::cin, line)) {
        auto key = core::Transliterator::normalize(line.substr(0, line.find('\t')));
        auto results = rules.search(key, dict.trie(), 160);
        for (auto& c : results) {
            auto folded = c.arabic;
            for (auto& x : folded) {
                if (x == U'أ' || x == U'إ' || x == U'آ')
                    x = U'ا';
                if (x == U'ة')
                    x = U'ه';
                if (x == U'ى')
                    x = U'ي';
            }
            const auto& trie = dict.trie();
            std::cout << key << '\t' << util::utf32_to_utf8(c.arabic) << '\t'
                      << std::log1p(c.frequency) << '\t' << trie.dialectLogCount(c.arabic) << '\t'
                      << trie.dialectLogCount(folded) << '\n';
        }
    }
}
