#include "core/endings.h"
#include <algorithm>

namespace laren::core {
namespace {
using SV = std::string_view;
using Arabic = std::u32string_view;
struct Stem {
    SV key;
    Arabic base;
};
constexpr Stem stems[] = {
    {"eb3at", U"ابعت"},     {"eba3at", U"ابعت"},    {"eb3t", U"ابعت"},   {"ib3at", U"ابعت"},
    {"ib3t", U"ابعت"},      {"eb3et", U"ابعت"},     {"eb3att", U"ابعت"}, {"ab3at", U"أبعت"},
    {"ab3t", U"أبعت"},      {"aba3at", U"أبعت"},    {"ba3at", U"بعت"},   {"ba3t", U"بعت"},
    {"b3t", U"بعت"},        {"b3at", U"بعت"},       {"be3at", U"بعت"},   {"ba3att", U"بعت"},
    {"ba3atet", U"بعتت"},   {"teb3at", U"تبعت"},    {"teb3t", U"تبعت"},  {"tb3t", U"تبعت"},
    {"tb3at", U"تبعت"},     {"yeb3at", U"يبعت"},    {"yb3t", U"يبعت"},   {"yb3at", U"يبعت"},
    {"neb3at", U"نبعت"},    {"nb3t", U"نبعت"},      {"nb3at", U"نبعت"},  {"bab3at", U"ببعت"},
    {"bb3t", U"ببعت"},      {"byeb3at", U"بيبعت"},  {"byb3t", U"بيبعت"}, {"hab3at", U"هبعت"},
    {"haba3at", U"هبعت"},   {"hab3t", U"هبعت"},     {"hb3t", U"هبعت"},   {"hb3at", U"هبعت"},
    {"hatb3at", U"هتبعت"},  {"hateb3at", U"هتبعت"}, {"hyb3t", U"هيبعت"}, {"hayeb3at", U"هيبعت"},
    {"haneb3at", U"هنبعت"}, {"ekteb", U"اكتب"},     {"ektb", U"اكتب"},   {"ektob", U"اكتب"},
    {"ektib", U"اكتب"},     {"iktib", U"اكتب"},     {"oktob", U"اكتب"},  {"oktub", U"اكتب"},
    {"aktob", U"أكتب"},     {"akteb", U"أكتب"},     {"katab", U"كتب"},   {"katabt", U"كتبت"},
    {"hat", U"هات"},        {"haat", U"هات"},       {"geeb", U"جيب"},    {"gib", U"جيب"},
    {"hageeb", U"هجيب"},    {"hagib", U"هجيب"},     {"tgeeb", U"تجيب"},  {"tgib", U"تجيب"},
    {"gebt", U"جبت"},       {"gibt", U"جبت"},       {"ngeeb", U"نجيب"},  {"ngib", U"نجيب"}};
struct Ending {
    SV key;
    Arabic suffix;
    Arabic variant;
};
constexpr Ending recipients[] = {
    {"lo", U"له", U"لو"},  {"loo", U"له", U"لو"}, {"lou", U"له", U"لو"}, {"lu", U"له", U"لو"},
    {"loh", U"له", U"لو"}, {"lh", U"له", U"لو"},  {"leh", U"له", U"لو"}, {"lha", U"لها", {}},
    {"laha", U"لها", {}},  {"leha", U"لها", {}},  {"lhaa", U"لها", {}},  {"lhom", U"لهم", {}},
    {"lhm", U"لهم", {}},   {"lhum", U"لهم", {}},  {"lehom", U"لهم", {}}, {"lahom", U"لهم", {}},
    {"lohom", U"لهم", {}}, {"lahum", U"لهم", {}}, {"li", U"لي", {}},     {"ly", U"لي", {}},
    {"lee", U"لي", {}},    {"lna", U"لنا", {}},   {"lena", U"لنا", {}},  {"lina", U"لنا", {}},
    {"lek", U"لك", {}},    {"lk", U"لك", {}},     {"lak", U"لك", {}},    {"lik", U"لك", {}},
    {"lekum", U"لكم", {}}, {"lokom", U"لكم", {}}, {"lkom", U"لكم", {}},  {"lkm", U"لكم", {}}};

} // namespace
std::vector<std::u32string> recipientForms(SV input) {
    if (input.size() < 5 || input.size() > 20)
        return {};
    bool andPrefix = input.starts_with('w');
    if (andPrefix)
        input.remove_prefix(1);
    for (const auto& stem : stems) {
        if (!input.starts_with(stem.key))
            continue;
        auto rest = input.substr(stem.key.size());
        Arabic object;
        for (const auto& [latin, suffix] :
             {Stem{"hom", U"هم"}, Stem{"hum", U"هم"}, Stem{"hm", U"هم"}, Stem{"hoo", U"هو"},
              Stem{"hou", U"هو"}, Stem{"ho", U"هو"}, Stem{"hu", U"هو"}, Stem{"ha", U"ها"},
              Stem{"o", U"هو"}, Stem{"u", U"هو"}}) {
            if (rest.starts_with(latin)) {
                object = suffix;
                rest.remove_prefix(latin.size());
                break;
            }
        }
        // Egyptian imperative forms may carry an object without a recipient.
        if (rest.empty() && !object.empty()) {
            if (object == U"هم" || stem.base == U"ابعت") {
                std::u32string direct(andPrefix ? U"و" : U"");
                direct += stem.base;
                direct += object == U"هو" ? U"ه" : object;
                return {std::move(direct)};
            }
            continue;
        }
        auto match = std::find_if(std::begin(recipients), std::end(recipients),
                                  [rest](const Ending& e) { return e.key == rest; });
        if (match == std::end(recipients))
            continue;
        std::u32string root(andPrefix ? U"و" : U"");
        root += stem.base;
        auto base = root;
        base += object;
        std::vector<std::u32string> result{base + std::u32string(match->suffix)};
        if (!match->variant.empty())
            result.push_back(base + std::u32string(match->variant));
        // The spoken short form may leave the direct object implicit.
        if (object.empty() &&
            (match->suffix == U"له" || match->suffix == U"لها" || match->suffix == U"لهم")) {
            result.push_back(root + U"هو" + std::u32string(match->suffix));
            if (result.size() < 3)
                result.push_back(root + U"ها" + std::u32string(match->suffix));
        }
        return result;
    }
    return {};
}
} // namespace laren::core
