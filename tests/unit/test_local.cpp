#include "core/rule_engine.h"
#include "dict/trie.h"
#include <cstdio>
#include <fstream>
#include <gtest/gtest.h>
#include <unistd.h>

using laren::core::RuleEngine;
using laren::dict::Trie;

namespace {
struct Packed : testing::Test {
    Trie original, copy;
    char path[24] = "arabizi-XXXXXX";
    void SetUp() override {
        int fd = mkstemp(path);
        ASSERT_NE(fd, -1);
        close(fd);
        original.insert(U"سلام", 100);
        original.insert(U"سلم", 9);
        original.insert(U"التطبيق", 12);
        original.insert(U"المستشفى", 8);
        original.insert(U"العصافير", 4);
        original.insert(U"بتشتغل", 3);
        original.insert(U"قلب", 80);
        ASSERT_TRUE(original.writeIndex(path));
    }
    void TearDown() override { std::remove(path); }
};
TEST_F(Packed, ReadsFrequenciesAndPrefixes) {
    ASSERT_TRUE(copy.loadIndex(path));
    EXPECT_EQ(copy.lookup(U"سلام"), 100u);
    EXPECT_EQ(copy.lookup(U"سلم"), 9u);
    EXPECT_FALSE(copy.lookup(U"سل"));
    EXPECT_TRUE(copy.has_prefix(U"الت"));
    EXPECT_FALSE(copy.has_prefix(U"سلط"));
    EXPECT_EQ(copy.prefix_search(U"سل").size(), 2u);
    EXPECT_EQ(copy.size(), original.size());
    EXPECT_EQ(copy.advance(UINT32_MAX, U'و'), UINT32_MAX);
    EXPECT_FALSE(copy.frequency(UINT32_MAX));
}
TEST_F(Packed, RejectsTruncatedIndex) {
    ASSERT_EQ(truncate(path, 20), 0);
    EXPECT_FALSE(copy.loadIndex(path));
    copy.insert(U"سلام", 1);
    EXPECT_EQ(copy.lookup(U"سلام"), 1u);
}
TEST_F(Packed, ValidatesOffsets) {
    std::fstream f(path, std::ios::in | std::ios::out | std::ios::binary);
    f.seekp(16 + 8);
    uint32_t offset = UINT32_MAX;
    f.write(reinterpret_cast<char*>(&offset), sizeof(offset));
    f.close();
    EXPECT_FALSE(copy.loadIndex(path));
}
TEST_F(Packed, RejectsLossyPacking) {
    original.insert(U"بلد", 90000);
    EXPECT_FALSE(original.writeIndex(path));
}
TEST_F(Packed, LongDefiniteWords) {
    ASSERT_TRUE(copy.loadIndex(path));
    RuleEngine engine;
    for (auto* trie : {&original, &copy}) {
        for (const auto& [key, expected] :
             std::vector<std::pair<std::string, std::u32string>>{{"eltatbee2", U"التطبيق"},
                                                                 {"elmostashfa", U"المستشفى"},
                                                                 {"el3asafeer", U"العصافير"},
                                                                 {"bteshta8al", U"بتشتغل"},
                                                                 {"2alb", U"قلب"}}) {
            auto result = engine.search(key, *trie, 3);
            ASSERT_FALSE(result.empty()) << key;
            EXPECT_EQ(result.front().arabic, expected);
            EXPECT_TRUE(result.front().exact_match);
        }
    }
}
TEST_F(Packed, DeduplicatesAndBounds) {
    ASSERT_TRUE(copy.loadIndex(path));
    RuleEngine engine;
    EXPECT_TRUE(engine.search("salam", copy, 0).empty());
    EXPECT_TRUE(engine.search(std::string(120, 'a'), copy, 4).empty());
    auto top = engine.search("salam", copy, 1);
    ASSERT_EQ(top.size(), 1u);
    EXPECT_EQ(top.front().arabic, U"سلام");
    auto all = engine.search("salaam", copy, 5);
    ASSERT_EQ(all.size(), 2u);
    EXPECT_NE(all[0].arabic, all[1].arabic);
}
} // namespace

#include "core/digits.h"
namespace {
TEST_F(Packed, IgnoresInvalidDialectProfile) {
    auto profile = std::string(path) + ".da";
    {
        std::ofstream f(profile);
        f << "LARDA001";
    }
    ASSERT_TRUE(copy.loadIndex(path));
    std::remove(profile.c_str());
    EXPECT_FALSE(copy.dialectEnabled());
    EXPECT_EQ(copy.lookup(U"سلام"), 100u);
}

TEST(ArabiziDigits, SupportsQafAndHamza) {
    using laren::core::matchesDigits;
    EXPECT_TRUE(matchesDigits("2alb", U"قلب"));
    EXPECT_TRUE(matchesDigits("2abl", U"قبل"));
    EXPECT_TRUE(matchesDigits("so2al", U"سؤال"));
    EXPECT_TRUE(matchesDigits("ra2y", U"رأي"));
    EXPECT_TRUE(matchesDigits("de2i2a", U"دقيقة"));
    EXPECT_FALSE(matchesDigits("de2i2a", U"دقية"));
    EXPECT_FALSE(matchesDigits("so2al", U"سال"));
    EXPECT_TRUE(matchesDigits("2a3ed", U"قاعد"));
    EXPECT_FALSE(matchesDigits("2a3ed", U"عقد"));
    EXPECT_TRUE(matchesDigits("7a22", U"حق"));
}
TEST(ArabiziDigits, RejectsLostAndSwappedSounds) {
    using laren::core::matchesDigits;
    for (auto [key, ok, bad] :
         std::vector<std::tuple<std::string, std::u32string, std::u32string>>{{"3", U"ع", U"أ"},
                                                                              {"4", U"ش", U"س"},
                                                                              {"5", U"خ", U"ح"},
                                                                              {"6", U"ط", U"ت"},
                                                                              {"7", U"ح", U"ه"},
                                                                              {"8", U"غ", U"ق"},
                                                                              {"9", U"ص", U"س"},
                                                                              {"3'", U"غ", U"ع"},
                                                                              {"7'", U"خ", U"ح"},
                                                                              {"6'", U"ظ", U"ز"},
                                                                              {"9'", U"ض", U"د"}}) {
        EXPECT_TRUE(matchesDigits(key, ok));
        EXPECT_FALSE(matchesDigits(key, bad));
    }
    EXPECT_EQ(laren::core::modelSpelling("4o8l"), "shoghl");
    EXPECT_EQ(laren::core::modelSpelling("3'ala6"), "ghalat");
    EXPECT_EQ(laren::core::modelSpelling("7'ala9"), "khalas");
}
TEST(ArabiziDigits, Identifiers) {
    for (auto item : {"123", "2FA", "4K", "5G", "64GB", "v2", "USB3", "abc123", "a01"})
        EXPECT_TRUE(laren::core::looksLikeIdentifier(item)) << item;
    for (auto word : {"salam", "2a3ed", "2ol", "saba7", "eb3atlo", "5aled", "7abibi", "2OLEELY"})
        EXPECT_FALSE(laren::core::looksLikeIdentifier(word)) << word;
}
} // namespace

TEST(ArabiziEndings, TanwinIsOptionalAndFinalOnly) {
    Trie dictionary;
    dictionary.insert(U"تقريبا", 70);
    dictionary.insert(U"فعلا", 20);
    dictionary.insert(U"غلطان", 90);
    dictionary.insert(U"غلطا", 1);
    dictionary.insert(U"كما", 475);
    dictionary.insert(U"كمان", 7);
    RuleEngine engine;
    for (auto [latin, expected] :
         std::vector<std::pair<std::string, std::u32string>>{{"ta2reban", U"تقريبا"},
                                                             {"fe3lan", U"فعلا"},
                                                             {"8al6an", U"غلطان"},
                                                             {"kaman", U"كمان"}}) {
        auto words = engine.search(latin, dictionary, 4);
        ASSERT_FALSE(words.empty()) << latin;
        EXPECT_EQ(words.front().arabic, expected) << latin;
    }
    dictionary.insert(U"تقريباب", 1);
    EXPECT_TRUE(engine.search("ta2rebanb", dictionary, 4).empty());
}
