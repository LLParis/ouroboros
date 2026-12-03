#include <initializer_list>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "utf8.hpp"

using U32 = std::vector<char32_t>;

// Bytes on the heap with nothing after them, so a read past the end is caught.
struct Bytes {
    std::vector<char> data;
    Bytes(std::initializer_list<int> values) {
        for (int v : values) data.push_back(static_cast<char>(v));
    }
    explicit Bytes(const std::string& s) : data(s.begin(), s.end()) {}
    std::string_view view() const { return std::string_view(data.data(), data.size()); }
};

TEST(round_trip_mixed_text) {
    U32 text = {'a', 0xE9, 0x20AC, 0x1F600, 'z'};
    std::string bytes = encode(text);
    CHECK_EQ(bytes.size(), std::size_t(11));
    CHECK(decode(Bytes(bytes).view()) == text);
    CHECK_EQ(count_chars(Bytes(bytes).view()), std::size_t(5));
}

TEST(bad_continuation_keeps_next_byte) {
    CHECK(decode(Bytes{0xE2, 0x82, 0x41, 0x42}.view()) == (U32{0xFFFD, 'A', 'B'}));
}

TEST(bytes_that_start_nothing) {
    CHECK(decode(Bytes{0xC0, 0x80}.view()) == (U32{0xFFFD, 0xFFFD}));
    CHECK(decode(Bytes{0xF5, 0x41, 0xFF}.view()) == (U32{0xFFFD, 'A', 0xFFFD}));
}

TEST(truncate_backs_up_to_a_boundary) {
    Bytes text(encode({'a', 0x20AC, 'b'}));
    CHECK(truncate(text.view(), 2) == "a");
    CHECK(truncate(text.view(), 3) == "a");
    CHECK_EQ(truncate(text.view(), 4).size(), std::size_t(4));
}

TEST(sequence_cut_off_at_the_end) {
    CHECK(decode(Bytes{'x', 0xF0, 0x9F, 0x98}.view()) == (U32{'x', 0xFFFD}));
    CHECK(decode(Bytes{0xE2}.view()) == U32{0xFFFD});
}

TEST(truncate_longer_than_input) {
    Bytes text(encode({0xE9, 0xE9}));
    CHECK_EQ(truncate(text.view(), 4).size(), std::size_t(4));
    CHECK_EQ(truncate(text.view(), 100).size(), std::size_t(4));
}

TEST_MAIN

