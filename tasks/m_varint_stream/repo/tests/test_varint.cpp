#include <cstdint>
#include <vector>

#include "mini_test.hpp"
#include "varint.hpp"

using Buf = std::vector<std::uint8_t>;

TEST(single_byte_values) {
    Buf b;
    put_uvarint(b, 0);
    put_uvarint(b, 1);
    put_uvarint(b, 127);
    CHECK(b == (Buf{0x00, 0x01, 0x7F}));
    VarintReader r(b.data(), b.size());
    CHECK_EQ(*r.read_u(), std::uint64_t(0));
    CHECK_EQ(*r.read_u(), std::uint64_t(1));
    CHECK_EQ(*r.read_u(), std::uint64_t(127));
    CHECK(r.error() == VarintError::None);
}

TEST(two_and_three_byte_layout) {
    Buf b;
    put_uvarint(b, 300);
    CHECK(b == (Buf{0xAC, 0x02}));
    b.clear();
    put_uvarint(b, 16384);
    CHECK(b == (Buf{0x80, 0x80, 0x01}));
    CHECK_EQ(uvarint_size(0), std::size_t(1));
    CHECK_EQ(uvarint_size(127), std::size_t(1));
    CHECK_EQ(uvarint_size(128), std::size_t(2));
    CHECK_EQ(uvarint_size(16384), std::size_t(3));
}

TEST(signed_values_use_zigzag) {
    Buf b;
    for (std::int64_t v : {0, -1, 1, -2}) put_svarint(b, v);
    CHECK(b == (Buf{0x00, 0x01, 0x02, 0x03}));
    VarintReader r(b.data(), b.size());
    for (std::int64_t v : {0, -1, 1, -2}) CHECK_EQ(*r.read_s(), v);
    Buf small, wide;
    put_svarint(small, -64);
    put_svarint(wide, 64);
    CHECK_EQ(small.size(), std::size_t(1));
    CHECK_EQ(wide.size(), std::size_t(2));
}

TEST(reads_values_in_order) {
    Buf b;
    const std::uint64_t values[] = {5, 300, 70000, 1, 2097151};
    for (std::uint64_t v : values) put_uvarint(b, v);
    VarintReader r(b.data(), b.size());
    for (std::uint64_t v : values) CHECK_EQ(*r.read_u(), v);
    CHECK_EQ(r.remaining(), std::size_t(0));
    CHECK_EQ(r.offset(), b.size());
}

TEST(skip_moves_past_whole_values) {
    Buf b;
    put_uvarint(b, 300);
    put_uvarint(b, 1);
    put_uvarint(b, 7);
    VarintReader r(b.data(), b.size());
    CHECK(r.skip(2));
    CHECK_EQ(r.offset(), std::size_t(3));
    CHECK_EQ(*r.read_u(), std::uint64_t(7));
}

TEST(large_values_round_trip) {
    Buf b;
    const std::uint64_t values[] = {(std::uint64_t(1) << 40) + 5, std::uint64_t(1) << 32, UINT64_MAX,
                                    std::uint64_t(1) << 63};
    for (std::uint64_t v : values) put_uvarint(b, v);
    CHECK_EQ(uvarint_size(UINT64_MAX), std::size_t(10));
    VarintReader r(b.data(), b.size());
    for (std::uint64_t v : values) CHECK_EQ(*r.read_u(), v);
    CHECK_EQ(r.remaining(), std::size_t(0));
}

TEST(cut_off_value_is_reported) {
    Buf whole;
    put_uvarint(whole, 300);
    Buf cut(whole.begin(), whole.begin() + 1);
    VarintReader r(cut.data(), cut.size());
    CHECK(!r.read_u().has_value());
    CHECK(r.error() == VarintError::Truncated);
}

TEST_MAIN

