#include <string>

#include "ctkit.hpp"
#include "mini_test.hpp"

static std::uint32_t reference_digest(const std::string& text) {
    std::uint32_t h = 0x811C9DC5u;
    std::uint32_t lane = 0x1D0F;
    std::size_t i = 0;
    for (; i + 4 <= text.size(); i += 4) {
        std::uint32_t word = 0;
        for (int k = 3; k >= 0; --k) word = (word << 8) | static_cast<unsigned char>(text[i + k]);
        const std::uint32_t mixed = h ^ word;
        const unsigned n = static_cast<unsigned>(i % 32);
        h = (n == 0 ? mixed : (mixed << n) | (mixed >> (32 - n))) * 16777619u;
        lane = ((lane ^ (h & 0xFF)) * 40503u) & 0xFFFF;
    }
    for (; i < text.size(); ++i) {
        lane = ((lane ^ static_cast<unsigned char>(text[i])) * 40503u) & 0xFFFF;
    }
    return h ^ (lane << 16);
}

TEST(rotate_values) {
    static_assert(ct::rotl32(0x12345678u, 8) == 0x34567812u);
    static_assert(ct::rotl32(0x80000000u, 1) == 1u);
    CHECK_EQ(ct::rotl32(0xF0000001u, 4), 0x0000001Fu);
}

TEST(digest_at_compile_time) {
    static constexpr std::uint32_t value = ct::digest("the quick brown fox jumps over the lazy dog");
    CHECK_EQ(value, reference_digest("the quick brown fox jumps over the lazy dog"));
}

TEST(digest_at_run_time) {
    const std::string text = "the quick brown fox jumps over the lazy dog";
    CHECK_EQ(ct::digest(text), reference_digest(text));
}

TEST(digest_of_high_bytes_at_compile_time) {
    static constexpr std::uint32_t value = ct::digest("caf\xC3\xA9 au lait \xFF\x80 end");
    CHECK_EQ(value, reference_digest("caf\xC3\xA9 au lait \xFF\x80 end"));
}

TEST(rfind_at_compile_time) {
    static_assert(ct::rfind_char("a/b/c", '/') == 3);
    static_assert(ct::rfind_char("abc", 'a') == 0);
    static_assert(ct::rfind_char("abc", 'z') == ct::npos);
    CHECK_EQ(ct::rfind_char("xyx", 'x'), std::size_t(2));
}

TEST(file_id_at_compile_time) {
    static constexpr std::uint32_t nested = ct::file_id("src/core/main.cpp");
    static constexpr std::uint32_t flat = ct::file_id("main.cpp");
    CHECK_EQ(nested, reference_digest("main.cpp"));
    CHECK_EQ(flat, nested);
}

TEST_MAIN
