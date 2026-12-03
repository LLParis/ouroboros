#include <cctype>
#include <random>
#include <string>
#include <vector>

#include "glob.hpp"
#include "mini_test.hpp"

TEST(icase_letters_and_ranges) {
    CHECK(glob_match("[A-Z]x", "qX", true));
    CHECK(glob_match("[a-f]", "C", true));
    CHECK(glob_match("[!a-z]", "5", true));
    CHECK(!glob_match("[!a-z]", "Q", true));
    CHECK(glob_match("\\Q", "q", true));
    CHECK(glob_match("ReadMe.*", "README.md", true));
    CHECK(!glob_match("[A-Z]", "q"));
}

TEST(star_against_text_with_stars) {
    CHECK(glob_match("*x", "*ax"));
    CHECK(glob_match("a*", "a*b"));
    CHECK(glob_match("**", "*"));
    CHECK(glob_match("*\\*", "ab*"));
    CHECK(!glob_match("*\\*", "ab"));
    CHECK(glob_match("?*", "*"));
}

TEST(odd_brackets) {
    CHECK(glob_match("[]", "[]"));
    CHECK(glob_match("[]]", "]"));
    CHECK(glob_match("[!]", "[!]"));
    CHECK(glob_match("[\\]]", "]"));
    CHECK(glob_match("[a\\-z]", "-"));
    CHECK(!glob_match("[a\\-z]", "b"));
    CHECK(glob_match("[+-0]", "/"));
    CHECK(!glob_match("?", ""));
    CHECK(!glob_match("", "a"));
}

TEST(many_stars_stay_fast) {
    std::string text(20000, 'a');
    std::string pat;
    for (int i = 0; i < 40; ++i) pat += "*a";
    CHECK(!glob_match(pat + "*b", text));
    CHECK(glob_match(pat + "*", text));
    CHECK(!glob_match("*[!a]*", text));
}

// Reference: elements first, then a table over (element, character) positions.
struct Elem {
    int kind;  // 0 literal, 1 any, 2 star, 3 class
    char c = 0;
    bool negate = false;
    std::vector<std::pair<char, char>> ranges;
};
static std::vector<Elem> parse(const std::string& p) {
    std::vector<Elem> out;
    for (std::size_t i = 0; i < p.size(); ++i) {
        if (p[i] == '*') { out.push_back({2}); continue; }
        if (p[i] == '?') { out.push_back({1}); continue; }
        if (p[i] == '\\' && i + 1 < p.size()) { out.push_back({0, p[++i]}); continue; }
        if (p[i] == '[') {
            Elem e{3};
            std::size_t j = i + 1;
            if (j < p.size() && p[j] == '!') { e.negate = true; ++j; }
            bool first = true;
            while (j < p.size() && (p[j] != ']' || first)) {
                first = false;
                char lo = p[j];
                if (lo == '\\' && j + 1 < p.size()) lo = p[++j];
                char hi = lo;
                if (j + 2 < p.size() && p[j + 1] == '-' && p[j + 2] != ']') { hi = p[j + 2]; j += 2; }
                e.ranges.push_back({lo, hi});
                ++j;
            }
            if (j < p.size()) { out.push_back(e); i = j; continue; }
        }
        out.push_back({0, p[i]});
    }
    return out;
}
static bool hits(char lo, char hi, char c, bool icase) {
    std::vector<char> forms{c};
    if (icase) { forms.push_back(char(std::tolower((unsigned char)c))); forms.push_back(char(std::toupper((unsigned char)c))); }
    for (char f : forms) if (lo <= f && f <= hi) return true;
    return false;
}
static bool reference(const std::string& p, const std::string& t, bool icase) {
    std::vector<Elem> e = parse(p);
    std::vector<std::vector<char>> ok(e.size() + 1, std::vector<char>(t.size() + 1, 0));
    ok[e.size()][t.size()] = 1;
    for (std::size_t i = e.size(); i-- > 0;)
        for (std::size_t j = t.size() + 1; j-- > 0;) {
            if (e[i].kind == 2) { ok[i][j] = ok[i + 1][j] || (j < t.size() && ok[i][j + 1]); continue; }
            if (j == t.size()) continue;
            bool one = e[i].kind == 1 || (e[i].kind == 0 && hits(e[i].c, e[i].c, t[j], icase));
            if (e[i].kind == 3) {
                bool in = false;
                for (auto& r : e[i].ranges) in = in || hits(r.first, r.second, t[j], icase);
                one = in != e[i].negate;
            }
            ok[i][j] = one && ok[i + 1][j + 1];
        }
    return ok[0][0];
}

TEST(random_patterns_match_reference) {
    const char* pieces[] = {"a", "b", "B", "*", "**", "?", "[ab]", "[!a]", "[a-c]", "[]a]", "[a-]", "[-b]", "\\*", "\\?",
                            "[", "]", "[!]b]", "[A-C]", "\\", "[\\]]", "[c-a]"};
    const char text_chars[] = "abcAB*?-][\\";
    std::mt19937 gen(31);
    for (int i = 0; i < 40000; ++i) {
        std::string p, t;
        for (int n = gen() % 6; n > 0; --n) p += pieces[gen() % 21];
        for (int n = gen() % 9; n > 0; --n) t += text_chars[gen() % 11];
        bool icase = gen() % 3 == 0;
        CHECK_EQ(glob_match(p, t, icase), reference(p, t, icase));
    }
}

TEST(random_texts_against_long_patterns) {
    std::mt19937 gen(77);
    const char text_chars[] = "ab*";
    for (int i = 0; i < 4000; ++i) {
        std::string p, t;
        for (int n = gen() % 10; n > 0; --n) p += "ab*?"[gen() % 4];
        for (int n = gen() % 16; n > 0; --n) t += text_chars[gen() % 3];
        CHECK_EQ(glob_match(p, t), reference(p, t, false));
    }
}

TEST_MAIN
