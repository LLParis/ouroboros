#include <array>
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

static constexpr std::array<char, 256> kAllBytes = [] {
    std::array<char, 256> bytes{};
    for (std::size_t i = 0; i < bytes.size(); ++i) bytes[i] = static_cast<char>(i);
    return bytes;
}();

TEST(rotate_by_every_amount) {
    static constexpr auto ok = [] {
        for (unsigned n = 0; n < 32; ++n) {
            const std::uint32_t r = ct::rotl32(1u, n);
            if (r != (std::uint64_t(1) << n)) return false;
        }
        return true;
    }();
    CHECK(ok);
    volatile unsigned zero = 0;
    CHECK_EQ(ct::rotl32(0xABCDEF01u, zero), 0xABCDEF01u);
}

TEST(mix_keeps_low_sixteen_bits) {
    static constexpr std::uint16_t top = ct::mix16(0xFFFF, 0);
    CHECK_EQ(top, std::uint16_t(25033));
    static constexpr std::uint16_t other = ct::mix16(0xFF00, 0xFF);
    CHECK_EQ(other, top);
}

TEST(load_is_unsigned_little_endian) {
    static constexpr std::uint32_t high = ct::load32("\xFF\x80\x01\xFE");
    CHECK_EQ(high, 0xFE0180FFu);
    const std::string text("\xFF\x80\x01\xFE");
    CHECK_EQ(ct::load32(text.data()), 0xFE0180FFu);
}

TEST(every_byte_value_agrees) {
    static constexpr std::uint32_t at_compile = ct::digest(std::string_view(kAllBytes.data(), kAllBytes.size()));
    const std::string text(kAllBytes.data(), kAllBytes.size());
    CHECK_EQ(at_compile, reference_digest(text));
    CHECK_EQ(ct::digest(text), reference_digest(text));
}

TEST(short_and_empty_inputs) {
    static constexpr std::uint32_t empty = ct::digest("");
    static constexpr std::uint32_t three = ct::digest("\xFFzz");
    CHECK_EQ(empty, reference_digest(""));
    CHECK_EQ(three, reference_digest("\xFFzz"));
}

TEST(rfind_and_base_name_edges) {
    static_assert(ct::rfind_char("", 'x') == ct::npos);
    static_assert(ct::rfind_char(std::string_view{}, 'x') == ct::npos);
    static_assert(ct::base_name("plain") == "plain");
    static_assert(ct::base_name("dir/") == "");
    static_assert(ct::base_name("/a") == "a");
    CHECK(ct::base_name(std::string("x/y")) == "y");
    CHECK_EQ(ct::rfind_char(std::string("abc"), 'q'), ct::npos);
}

TEST_MAIN
