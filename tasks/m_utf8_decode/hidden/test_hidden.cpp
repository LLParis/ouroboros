#include <initializer_list>
#include <random>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "utf8.hpp"

using U32 = std::vector<char32_t>;
struct Bytes {
    std::vector<char> data;
    Bytes(std::initializer_list<int> values) {
        for (int v : values) data.push_back(static_cast<char>(v));
    }
    explicit Bytes(const std::string& s) : data(s.begin(), s.end()) {}
    std::string_view view() const { return std::string_view(data.data(), data.size()); }
};
static U32 repl(int n) { return U32(n, char32_t(0xFFFD)); }

// Reference decoder driven directly by table 3-7.
struct Row { int lead_lo, lead_hi, len, lo, hi; };
static const Row kRows[] = {{0xC2, 0xDF, 2, 0x80, 0xBF}, {0xE0, 0xE0, 3, 0xA0, 0xBF}, {0xE1, 0xEC, 3, 0x80, 0xBF},
                            {0xED, 0xED, 3, 0x80, 0x9F}, {0xEE, 0xEF, 3, 0x80, 0xBF}, {0xF0, 0xF0, 4, 0x90, 0xBF},
                            {0xF1, 0xF3, 4, 0x80, 0xBF}, {0xF4, 0xF4, 4, 0x80, 0x8F}};
static U32 reference(const std::vector<unsigned char>& s) {
    U32 out;
    std::size_t i = 0;
    while (i < s.size()) {
        int b = s[i];
        if (b < 0x80) { out.push_back(b); ++i; continue; }
        const Row* row = nullptr;
        for (const Row& r : kRows) if (b >= r.lead_lo && b <= r.lead_hi) row = &r;
        if (!row) { out.push_back(0xFFFD); ++i; continue; }
        std::size_t k = 1;
        char32_t cp = b & (0xFF >> (row->len + 1));
        while (k < std::size_t(row->len) && i + k < s.size()) {
            int c = s[i + k], lo = k == 1 ? row->lo : 0x80, hi = k == 1 ? row->hi : 0xBF;
            if (c < lo || c > hi) break;
            cp = (cp << 6) | (c & 0x3F);
            ++k;
        }
        out.push_back(k == std::size_t(row->len) ? cp : char32_t(0xFFFD));
        i += k;
    }
    return out;
}

TEST(exact_replacement_counts) {
    CHECK(decode(Bytes{0xE0, 0x80, 0x80}.view()) == repl(3));
    CHECK(decode(Bytes{0xED, 0xA0, 0x80}.view()) == repl(3));
    CHECK(decode(Bytes{0xF0, 0x80, 0x80, 0x80}.view()) == repl(4));
    CHECK(decode(Bytes{0xF4, 0x90, 0x80, 0x80}.view()) == repl(4));
    CHECK(decode(Bytes{0xE0, 0xA0, 0x41}.view()) == (U32{0xFFFD, 'A'}));
    CHECK(decode(Bytes{0xF1, 0x80, 0x80, 0xE1, 0x80, 0xC2}.view()) == repl(3));
}

TEST(edges_of_each_row_decode) {
    CHECK(decode(Bytes{0xE0, 0xA0, 0x80}.view()) == U32{0x800});
    CHECK(decode(Bytes{0xED, 0x9F, 0xBF}.view()) == U32{0xD7FF});
    CHECK(decode(Bytes{0xEE, 0x80, 0x80}.view()) == U32{0xE000});
    CHECK(decode(Bytes{0xEF, 0xBF, 0xBF}.view()) == U32{0xFFFF});
    CHECK(decode(Bytes{0xF0, 0x90, 0x80, 0x80}.view()) == U32{0x10000});
    CHECK(decode(Bytes{0xF4, 0x8F, 0xBF, 0xBF}.view()) == U32{0x10FFFF});
}

TEST(every_cut_of_a_long_sequence) {
    CHECK(decode(Bytes{0xF0}.view()) == repl(1));
    CHECK(decode(Bytes{0xF0, 0x9F}.view()) == repl(1));
    CHECK(decode(Bytes{0xF0, 0x9F, 0x98}.view()) == repl(1));
    CHECK(decode(Bytes{0xF0, 0x9F, 0x98, 0x80}.view()) == U32{0x1F600});
    CHECK(decode(std::string_view()).empty());
}

TEST(encode_round_trips_every_code_point) {
    for (char32_t cp = 0; cp <= 0x110010; ++cp) {
        std::string bytes = encode({cp});
        bool scalar = cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF);
        std::size_t want = !scalar ? 3 : cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
        CHECK_EQ(bytes.size(), want);
        U32 back = decode(bytes);
        CHECK(back.size() == 1 && back[0] == (scalar ? cp : char32_t(0xFFFD)));
    }
    CHECK(encode({0xFFFFFFFF}) == "\xEF\xBF\xBD");
}

static std::vector<unsigned char> random_bytes(std::mt19937& gen) {
    static const int alphabet[] = {0x00, 0x41, 0x7F, 0x80, 0x8F, 0x90, 0x9F, 0xA0, 0xBF, 0xC0, 0xC1, 0xC2, 0xDF,
                                   0xE0, 0xE1, 0xEC, 0xED, 0xEE, 0xEF, 0xF0, 0xF1, 0xF3, 0xF4, 0xF5, 0xFF};
    std::vector<unsigned char> s(gen() % 14);
    for (auto& b : s) b = static_cast<unsigned char>(alphabet[gen() % 25]);
    return s;
}

TEST(random_bytes_match_table_3_7) {
    std::mt19937 gen(5);
    for (int i = 0; i < 60000; ++i) {
        std::vector<unsigned char> s = random_bytes(gen);
        std::string_view v(reinterpret_cast<const char*>(s.data()), s.size());
        CHECK(decode(v) == reference(s));
    }
}

TEST(count_chars_matches_decode_on_any_bytes) {
    std::mt19937 gen(6);
    for (int i = 0; i < 30000; ++i) {
        std::vector<unsigned char> s = random_bytes(gen);
        std::string_view v(reinterpret_cast<const char*>(s.data()), s.size());
        CHECK_EQ(count_chars(v), reference(s).size());
    }
}

TEST(truncate_is_the_longest_clean_prefix) {
    static const char32_t points[] = {'a', 0xE9, 0x7FF, 0x800, 0xFFFF, 0x10000, 0x10FFFF};
    std::mt19937 gen(7);
    for (int round = 0; round < 300; ++round) {
        U32 text;
        std::size_t count = gen() % 8;
        for (std::size_t i = 0; i < count; ++i) text.push_back(points[gen() % 7]);
        Bytes bytes(encode(text));
        std::string_view v = bytes.view();
        for (std::size_t max = 0; max <= v.size() + 2; ++max) {
            std::size_t want = 0, used = 0;
            for (char32_t cp : text) {
                used += encode({cp}).size();
                if (used <= max) want = used;
            }
            std::string_view got = truncate(v, max);
            CHECK_EQ(got.size(), want);
            CHECK(got.data() == v.data());
        }
    }
}

TEST_MAIN
