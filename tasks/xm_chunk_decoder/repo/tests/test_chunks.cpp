#include <string>
#include <vector>

#include "chunk_decoder.hpp"
#include "chunk_size.hpp"
#include "mini_test.hpp"

using Err = ChunkDecoder::Error;

TEST(one_chunk) {
    ChunkDecoder d;
    std::string msg = "5\r\nhello\r\n0\r\n\r\n";
    CHECK_EQ(d.feed(msg), msg.size());
    CHECK(d.done());
    CHECK(!d.failed());
    CHECK(d.body() == "hello");
    CHECK(d.trailers().empty());
}

TEST(several_chunks_and_hex_sizes) {
    ChunkDecoder d;
    std::string msg = "a\r\n0123456789\r\n1A\r\nabcdefghijklmnopqrstuvwxyz\r\n0\r\n\r\n";
    CHECK_EQ(d.feed(msg), msg.size());
    CHECK(d.done());
    CHECK(d.body() == "0123456789abcdefghijklmnopqrstuvwxyz");
    CHECK_EQ(hex_digit('F'), 15);
    CHECK_EQ(hex_digit('g'), -1);
}

TEST(a_piece_may_end_inside_the_data) {
    ChunkDecoder d;
    std::string first = "1a\r\nabcdefghij";
    std::string second = "klmnopqrstuvwxyz\r\n0\r\n\r\n";
    CHECK_EQ(d.feed(first), first.size());
    CHECK(!d.done());
    CHECK(d.body() == "abcdefghij");
    CHECK_EQ(d.feed(second), second.size());
    CHECK(d.done());
    CHECK(d.body() == "abcdefghijklmnopqrstuvwxyz");
}

TEST(a_piece_may_end_inside_the_size) {
    ChunkDecoder d;
    CHECK_EQ(d.feed("1"), std::size_t(1));
    CHECK_EQ(d.feed("0\r\n0123456789abcdef\r\n"), std::size_t(21));
    CHECK_EQ(d.feed(""), std::size_t(0));
    CHECK_EQ(d.feed("0\r\n\r\n"), std::size_t(5));
    CHECK(d.done());
    CHECK(d.body() == "0123456789abcdef");
}

TEST(extensions_are_ignored) {
    ChunkDecoder d;
    std::string msg = "3;name=value\r\nabc\r\n0;last\r\n\r\n";
    CHECK_EQ(d.feed(msg), msg.size());
    CHECK(d.done());
    CHECK(d.body() == "abc");
}

TEST(trailers_are_collected) {
    ChunkDecoder d;
    std::string msg = "2\r\nhi\r\n0\r\nChecksum: abc123\r\nServer-Timing: total;dur=5\r\n\r\n";
    CHECK_EQ(d.feed(msg), msg.size());
    CHECK(d.done());
    CHECK(d.trailers() == (std::vector<std::string>{"Checksum: abc123", "Server-Timing: total;dur=5"}));
}

TEST(done_only_after_the_last_byte) {
    ChunkDecoder d;
    std::string msg = "1\r\nx\r\n0\r\n\r";
    CHECK_EQ(d.feed(msg), msg.size());
    CHECK(!d.done());
    CHECK_EQ(d.feed("\n"), std::size_t(1));
    CHECK(d.done());
}

TEST(a_bad_size_stops_the_decoder) {
    ChunkDecoder d;
    CHECK_EQ(d.feed("3\r\nabc\r\nzz\r\n"), std::size_t(8));
    CHECK(d.failed());
    CHECK(d.error() == Err::BadSize);
    CHECK(d.body() == "abc");
    CHECK_EQ(d.feed("0\r\n\r\n"), std::size_t(0));
    CHECK(!d.done());
}

TEST(reset_starts_over) {
    ChunkDecoder d;
    d.feed("3\r\nabc\r\nX");
    CHECK(d.failed());
    d.reset();
    CHECK(!d.failed());
    CHECK(d.error() == Err::None);
    CHECK(d.body().empty());
    std::string msg = "1\r\nz\r\n0\r\n\r\n";
    CHECK_EQ(d.feed(msg), msg.size());
    CHECK(d.body() == "z");
}

TEST_MAIN

