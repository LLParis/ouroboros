#include <algorithm>
#include <cstdint>
#include <memory>
#include <random>
#include <vector>

#include "mini_test.hpp"
#include "varint.hpp"

using Buf = std::vector<std::uint8_t>;

// The bytes in a heap block of exactly their size, so a read past the end shows.
struct Tight {
    std::unique_ptr<std::uint8_t[]> block;
    std::size_t size;
    explicit Tight(const Buf& b) : block(new std::uint8_t[b.size()]), size(b.size()) {
        std::copy(b.begin(), b.end(), block.get());
    }
    VarintReader reader() const { return VarintReader(block.get(), size); }
};

static Buf run(std::size_t n, std::uint8_t fill, Buf tail = {}) {
    Buf b(n, fill);
    b.insert(b.end(), tail.begin(), tail.end());
    return b;
}

static VarintError first_error(const Buf& b) {
    Tight t(b);
    VarintReader r = t.reader();
    bool ok = r.read_u().has_value();
    if (!ok && r.offset() != 0) throw std::runtime_error("cursor moved on a failed read");
    if (ok != (r.error() == VarintError::None)) throw std::runtime_error("error() disagrees with the result");
    return r.error();
}

TEST(a_failed_read_leaves_the_cursor) {
    Tight t(Buf{0x05, 0x80, 0x80});
    VarintReader r = t.reader();
    CHECK(r.error() == VarintError::None);
    CHECK_EQ(*r.read_u(), std::uint64_t(5));
    CHECK(r.error() == VarintError::None);
    for (int attempt = 0; attempt < 3; ++attempt) {
        CHECK(!r.read_u().has_value());
        CHECK(r.error() == VarintError::Truncated);
        CHECK_EQ(r.offset(), std::size_t(1));
        CHECK_EQ(r.remaining(), std::size_t(2));
    }
    CHECK(!r.read_s().has_value());
    CHECK_EQ(r.offset(), std::size_t(1));
}

TEST(an_empty_range_is_truncated) {
    VarintReader none(nullptr, 0);
    CHECK(none.skip(0));
    CHECK(!none.read_u().has_value());
    CHECK(none.error() == VarintError::Truncated);
    CHECK_EQ(none.offset(), std::size_t(0));
    CHECK(!none.skip(1));
    CHECK(first_error(Buf{}) == VarintError::Truncated);
    Tight t(Buf{0x07});
    VarintReader r = t.reader();
    CHECK_EQ(*r.read_u(), std::uint64_t(7));
    CHECK(!r.read_u().has_value());
    CHECK(r.error() == VarintError::Truncated);
    CHECK_EQ(r.offset(), std::size_t(1));
}

TEST(overlong_encodings_are_refused) {
    CHECK(first_error(Buf{0x80, 0x00}) == VarintError::Overlong);
    CHECK(first_error(Buf{0xFF, 0x80, 0x00}) == VarintError::Overlong);
    CHECK(first_error(Buf{0x81, 0x80, 0x80, 0x00, 0x01}) == VarintError::Overlong);
    CHECK(first_error(Buf{0x00}) == VarintError::None);
    CHECK(first_error(Buf{0x80, 0x01}) == VarintError::None);
    CHECK(first_error(Buf{0x80, 0x80, 0x01}) == VarintError::None);
    Tight t(Buf{0x00, 0x80, 0x00});
    VarintReader r = t.reader();
    CHECK_EQ(*r.read_u(), std::uint64_t(0));
    CHECK(!r.read_u().has_value());
    CHECK(r.error() == VarintError::Overlong);
    CHECK_EQ(r.offset(), std::size_t(1));
}

TEST(the_tenth_byte_decides_overflow) {
    {
        Tight t(run(9, 0xFF, {0x01}));
        VarintReader r = t.reader();
        CHECK_EQ(*r.read_u(), UINT64_MAX);
        CHECK_EQ(r.remaining(), std::size_t(0));
    }
    {
        Tight t(run(9, 0x80, {0x01}));
        VarintReader r = t.reader();
        CHECK_EQ(*r.read_u(), std::uint64_t(1) << 63);
    }
    CHECK(first_error(run(9, 0xFF, {0x02})) == VarintError::Overflow);
    CHECK(first_error(run(9, 0xFF, {0x7F})) == VarintError::Overflow);
    CHECK(first_error(run(9, 0x80, {0x03, 0x00})) == VarintError::Overflow);
    CHECK(first_error(run(10, 0x80, {0x01})) == VarintError::Overflow);
    CHECK(first_error(run(10, 0xFF)) == VarintError::Overflow);
    CHECK(first_error(run(14, 0x80)) == VarintError::Overflow);
    CHECK(first_error(run(9, 0x80)) == VarintError::Truncated);
    CHECK(first_error(run(9, 0x80, {0x00})) == VarintError::Overlong);
}

TEST(signed_extremes_round_trip) {
    const std::int64_t values[] = {INT64_MIN, INT64_MAX, -1, 0, 1, INT64_MIN + 1, -4611686018427387904LL};
    Buf b;
    for (std::int64_t v : values) put_svarint(b, v);
    Tight t(b);
    VarintReader r = t.reader();
    for (std::int64_t v : values) CHECK_EQ(*r.read_s(), v);
    CHECK_EQ(r.remaining(), std::size_t(0));
    Buf lowest, highest;
    put_svarint(lowest, INT64_MIN);
    put_svarint(highest, INT64_MAX);
    CHECK(lowest == run(9, 0xFF, {0x01}));
    CHECK(highest == run(1, 0xFE, {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01}));
}

TEST(skip_stops_at_the_first_bad_value) {
    Tight t(Buf{0x01, 0xAC, 0x02, 0x80, 0x00, 0x05});
    VarintReader r = t.reader();
    CHECK(!r.skip(3));
    CHECK_EQ(r.offset(), std::size_t(3));
    CHECK(r.error() == VarintError::Overlong);
    VarintReader again = t.reader();
    CHECK(again.skip(2));
    CHECK(again.error() == VarintError::None);
    CHECK(!again.read_s().has_value());
    CHECK(again.error() == VarintError::Overlong);
    CHECK_EQ(again.offset(), std::size_t(3));
}

TEST(sizes_match_the_encoding_at_every_bit_length) {
    for (unsigned bit = 0; bit < 64; ++bit) {
        std::uint64_t base = std::uint64_t(1) << bit;
        for (std::uint64_t v : {base - 1, base, base | 1}) {
            Buf b;
            put_uvarint(b, v);
            std::size_t bits = 0;
            for (std::uint64_t x = v; x != 0; x >>= 1) ++bits;
            CHECK_EQ(b.size(), std::max<std::size_t>(1, (bits + 6) / 7));
            CHECK_EQ(uvarint_size(v), b.size());
            Tight t(b);
            VarintReader r = t.reader();
            CHECK_EQ(*r.read_u(), v);
            CHECK_EQ(r.remaining(), std::size_t(0));
            CHECK(r.error() == VarintError::None);
        }
    }
}

TEST(every_cut_of_a_stream_reads_what_fits) {
    const std::uint64_t values[] = {1, 300, std::uint64_t(1) << 35, UINT64_MAX, 0, 127, 128};
    Buf stream;
    std::vector<std::size_t> ends;
    for (std::uint64_t v : values) {
        put_uvarint(stream, v);
        ends.push_back(stream.size());
    }
    for (std::size_t cut = 0; cut <= stream.size(); ++cut) {
        Tight t(Buf(stream.begin(), stream.begin() + cut));
        VarintReader r = t.reader();
        std::size_t whole = 0;
        while (whole < ends.size() && ends[whole] <= cut) {
            CHECK_EQ(*r.read_u(), values[whole]);
            ++whole;
        }
        std::size_t at = whole == 0 ? 0 : ends[whole - 1];
        CHECK(!r.read_u().has_value());
        CHECK(r.error() == VarintError::Truncated);
        CHECK_EQ(r.offset(), at);
        CHECK_EQ(r.remaining(), cut - at);
    }
}

TEST(random_values_round_trip) {
    std::mt19937_64 gen(128);
    std::vector<std::uint64_t> raw;
    Buf b;
    for (int i = 0; i < 3000; ++i) {
        std::uint64_t v = gen() >> (gen() % 64);
        raw.push_back(v);
        if (i % 2 == 0) put_uvarint(b, v);
        else put_svarint(b, static_cast<std::int64_t>(v));
    }
    Tight t(b);
    VarintReader r = t.reader();
    for (int i = 0; i < 3000; ++i) {
        if (i % 2 == 0) CHECK_EQ(*r.read_u(), raw[i]);
        else CHECK_EQ(*r.read_s(), static_cast<std::int64_t>(raw[i]));
    }
    CHECK_EQ(r.remaining(), std::size_t(0));
    CHECK(!r.read_u().has_value());
}

TEST_MAIN
