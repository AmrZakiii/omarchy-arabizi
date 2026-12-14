#include "core/endings.h"
#include "core/personal.h"
#include "core/spelling.h"
#include "util/unicode.h"
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
using namespace laren::core;
TEST(Endings, SendToHimAndHer) {
    const std::vector<std::u32string> him{U"ابعتله", U"ابعتلو", U"ابعتهوله"};
    EXPECT_EQ(recipientForms("eb3atlo"), him);
    for (const auto& [latin, arabic] :
         std::vector<std::pair<std::string, std::u32string>>{{"eb3atlha", U"ابعتلها"},
                                                             {"eb3atleha", U"ابعتلها"},
                                                             {"eb3atlhom", U"ابعتلهم"},
                                                             {"eb3atholo", U"ابعتهوله"},
                                                             {"eb3atholha", U"ابعتهولها"},
                                                             {"eb3athalha", U"ابعتهالها"},
                                                             {"eb3athalo", U"ابعتهاله"},
                                                             {"web3atlo", U"وابعتله"},
                                                             {"hab3atlo", U"هبعتله"},
                                                             {"eb3athaly", U"ابعتهالي"},
                                                             {"ektoblha", U"اكتبلها"},
                                                             {"geeblo", U"جيبله"}}) {
        auto forms = recipientForms(latin);
        ASSERT_FALSE(forms.empty()) << latin;
        EXPECT_EQ(forms.front(), arabic);
    }
}
TEST(Endings, DirectObjects) {
    for (const auto& [key, expected] :
         std::vector<std::pair<std::string, std::u32string>>{{"eb3athom", U"ابعتهم"},
                                                             {"eb3athomly", U"ابعتهملي"},
                                                             {"eb3ato", U"ابعته"},
                                                             {"eb3atolo", U"ابعتهوله"},
                                                             {"eb3atolha", U"ابعتهولها"},
                                                             {"eb3atha", U"ابعتها"}}) {
        auto forms = recipientForms(key);
        ASSERT_FALSE(forms.empty()) << key;
        EXPECT_EQ(forms.front(), expected);
    }
}
TEST(Endings, RejectUnknownStemsAndSuffixes) {
    for (auto s : {"hello", "hallow", "salamlo", "ektexblo", "eb3atlos", "eb3at", "123", ""}) {
        EXPECT_TRUE(recipientForms(s).empty()) << s;
    }
}
TEST(Teaching, ReplacementAndLiteral) {
    Spelling edit("eb3atlo", {"ابعتله", "ابعتلو", "eb3atlo"}, 1);
    EXPECT_EQ(edit.value(), "ابعتلو");
    edit.cycle(1);
    EXPECT_EQ(edit.value(), "=");
    edit.cycle(1);
    EXPECT_EQ(edit.value(), "ابعتله");
    edit.cycle(-1);
    for (char c : std::string("zyzwsh"))
        edit.type(c);
    EXPECT_EQ(edit.value(), "زيزوش");
    edit.selectAll();
    for (char c : std::string("Akl"))
        edit.type(c);
    EXPECT_EQ(edit.value(), "أكل");
}
TEST(Teaching, ClickEveryLetter) {
    std::istringstream data(Spelling::alphabet());
    std::string token;
    int count = 0;
    while (data >> token) {
        auto [letter, width] = laren::util::decode_codepoint(token);
        Spelling clicked("x", {"x"}, 0), typed("x", {"x"}, 0);
        clicked.insert(letter);
        for (char c : token.substr(width))
            typed.type(c);
        EXPECT_EQ(typed.text(), clicked.text()) << token;
        EXPECT_FALSE(typed.value().empty());
        ++count;
    }
    EXPECT_EQ(count, 36);
}
TEST(Teaching, EditsInTheMiddleAndCanUndoSelection) {
    Spelling edit("family", {"سلم", "family"}, 0);
    edit.home(true);
    edit.move(-1);
    edit.type('a');
    EXPECT_EQ(edit.value(), "سلام");
    edit.erase(true);
    EXPECT_EQ(edit.value(), "سلم");
    edit.home(false);
    edit.erase(false);
    edit.type('7');
    EXPECT_EQ(edit.value(), "حلم");
    edit.select(0);
    EXPECT_EQ(edit.value(), "سلم");
    edit.clear();
    EXPECT_TRUE(edit.value().empty());
    for (char c : std::string("fy albyt "))
        edit.type(c);
    EXPECT_EQ(edit.value(), "في البيت");
}
TEST(Teaching, PairsAndLimits) {
    Spelling edit("word", {}, 0);
    for (char c : std::string("shkhghthdh"))
        edit.type(c);
    EXPECT_EQ(edit.value(), "شخغثذ");
    for (int i = 0; i < 150; ++i)
        edit.insert(U'د');
    EXPECT_EQ(edit.draft.size(), 128u);
    EXPECT_FALSE(edit.value().empty());
}
struct Preferences : testing::Test {
    char work[30] = "personal-XXXXXX";
    std::filesystem::path path;
    void SetUp() override {
        ASSERT_TRUE(mkdtemp(work));
        path = std::filesystem::path(work) / "personal.tsv";
    }
    void TearDown() override { std::filesystem::remove_all(work); }
};
TEST_F(Preferences, SavesOnlyRequestedWordsAndForgets) {
    PersonalWords prefs(path);
    EXPECT_TRUE(prefs.reload());
    EXPECT_EQ(prefs.get("eb3atlo"), "");
    EXPECT_FALSE(std::filesystem::exists(path));
    EXPECT_TRUE(prefs.set("Eb3atlo", "ابعتلو"));
    struct stat st{};
    ASSERT_EQ(stat(path.c_str(), &st), 0);
    EXPECT_EQ(st.st_mode & 0777, 0600u);
    PersonalWords fresh(path);
    EXPECT_TRUE(fresh.reload());
    EXPECT_EQ(fresh.get("EB3ATLO"), "ابعتلو");
    EXPECT_TRUE(fresh.set("eb3atlo", "ابعتله"));
    EXPECT_TRUE(prefs.set("second", "في البيت"));
    EXPECT_EQ(prefs.get("eb3atlo"), "ابعتله");
    EXPECT_TRUE(fresh.set("Eb3atlo", ""));
    EXPECT_EQ(fresh.get("eb3atlo"), "");
    EXPECT_EQ(fresh.get("second"), "في البيت");
}
TEST_F(Preferences, NoUnwantedAliasesOrInvalidWords) {
    PersonalWords prefs(path);
    EXPECT_TRUE(prefs.set("zizoosh", "زيزوش"));
    EXPECT_EQ(prefs.get("zizosh"), "");
    EXPECT_TRUE(prefs.set("ProjectName", "="));
    EXPECT_EQ(prefs.get("projectName"), "=");
    for (auto bad : {"1234", "foo.bar", "a\tb", "ab c", "'abc", "abc\n", ""}) {
        EXPECT_FALSE(prefs.set(bad, "أحمد"));
    }
    for (auto bad : {"x", "abc\txyz", "سلام\n", " ", "ء\t", "ــ", "😊"}) {
        EXPECT_FALSE(prefs.set("word", bad));
    }
}
TEST_F(Preferences, DoesNotOverwriteInvalidInput) {
    std::ofstream(path) << "unfinished entry\n";
    PersonalWords prefs(path);
    EXPECT_FALSE(prefs.set("key", "كلمة"));
    std::string contents;
    std::getline(std::ifstream(path), contents);
    EXPECT_EQ(contents, "unfinished entry");
}
} // namespace
