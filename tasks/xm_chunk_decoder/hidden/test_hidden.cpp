#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "chunk_decoder.hpp"
#include "chunk_size.hpp"
#include "mini_test.hpp"

using Err = ChunkDecoder::Error;

struct Outcome {
    std::size_t consumed = 0;
    bool done = false;
    Err error = Err::None;
    std::string body;
    std::vector<std::string> trailers;
    bool operator==(const Outcome&) const = default;
};

// Feeds `text` cut at the given positions (ascending).
static Outcome run(const std::string& text, const std::vector<std::size_t>& cuts, ChunkDecoder::Limits limits = {}) {
    ChunkDecoder d(limits);
    Outcome out;
    std::size_t from = 0;
    std::vector<std::size_t> ends = cuts;
    ends.push_back(text.size());
    for (std::size_t end : ends) {
        std::string piece = text.substr(from, end - from);  // own heap copy per piece
        std::size_t used = d.feed(piece);
        out.consumed += used;
        if (used != piece.size()) break;
        from = end;
    }
    out.done = d.done();
    out.error = d.error();
    out.body = d.body();
    out.trailers = d.trailers();
    if (d.failed() != (d.error() != Err::None)) out.consumed = 999999;
    return out;
}

static const std::string kMessage =
    "5\r\nhello\r\n"
    "00001A \t;ext=\"a;b\"\r\nabcdefghijklmnopqrstuvwxyz\r\n"
    "1\t\r\n\r\r\n"
    "2;\r\n\n\n\r\n"
    "0 ; bye\r\n"
    "Trailer-One: 1\r\n"
    ": odd but allowed\r\n"
    "\r\n";

static Outcome expected_message() {
    Outcome want;
    want.consumed = kMessage.size();
    want.done = true;
    want.body = std::string("helloabcdefghijklmnopqrstuvwxyz\r\n\n");
    want.trailers = {"Trailer-One: 1", ": odd but allowed"};
    return want;
}

TEST(the_whole_message_at_once) {
    CHECK(run(kMessage, {}) == expected_message());
}

TEST(every_cut_into_two_pieces) {
    Outcome want = expected_message();
    for (std::size_t cut = 0; cut <= kMessage.size(); ++cut) CHECK(run(kMessage, {cut}) == want);
}

TEST(one_byte_at_a_time) {
    std::vector<std::size_t> cuts;
    for (std::size_t i = 1; i < kMessage.size(); ++i) cuts.push_back(i);
    CHECK(run(kMessage, cuts) == expected_message());
    ChunkDecoder d;
    for (char c : std::string("3\r\nabc\r\n0\r\n\r\n")) {
        CHECK(!d.done());
        std::string one(1, c);
        CHECK_EQ(d.feed(std::string_view()), std::size_t(0));
        CHECK_EQ(d.feed(one), std::size_t(1));
    }
    CHECK(d.done());
    CHECK(d.body() == "abc");
}

TEST(cuts_between_cr_and_lf) {
    std::string msg = "4;x\r\nwxyz\r\n3 \r\nabc\r\n0\r\nT: 1\r\n\r\n";
    Outcome want;
    want.consumed = msg.size();
    want.done = true;
    want.body = "wxyzabc";
    want.trailers = {"T: 1"};
    std::vector<std::size_t> after_cr;
    for (std::size_t i = 0; i < msg.size(); ++i) {
        if (msg[i] == '\r') {
            CHECK(run(msg, {i + 1}) == want);
            CHECK(run(msg, {i, i + 1}) == want);
            after_cr.push_back(i + 1);
        }
    }
    CHECK(run(msg, after_cr) == want);
}

TEST(errors_do_not_depend_on_the_cut) {
    struct Case { std::string text; std::size_t consumed; Err error; std::string body; };
    const Case cases[] = {
        {"3\r\nabc\r\nzz\r\n", 8, Err::BadSize, "abc"},
        {"3\rXabc", 2, Err::BadLineEnd, ""},
        {"3\r\nabcd\r\n", 6, Err::BadLineEnd, "abc"},
        {"3\r\nabc\rX", 7, Err::BadLineEnd, "abc"},
        {"3\r\nabc\n", 6, Err::BadLineEnd, "abc"},
        {"3;e\nabc", 3, Err::BadLineEnd, ""},
        {"0\r\nA: b\nC: d\r\n\r\n", 7, Err::BadLineEnd, ""},
        {"0\r\nA: b\rX\r\n", 8, Err::BadLineEnd, ""},
        {"0\r\n\rX", 4, Err::BadLineEnd, ""},
        {"0\r\n\n", 3, Err::BadLineEnd, ""},
        {"2\r\nok\r\n\n", 7, Err::BadSize, "ok"},
        {"3\nabc", 1, Err::BadSize, ""},
    };
    for (const Case& c : cases) {
        for (std::size_t cut = 0; cut <= c.text.size(); ++cut) {
            Outcome got = run(c.text, {cut});
            CHECK_EQ(got.consumed, c.consumed);
            CHECK(got.error == c.error);
            CHECK(!got.done);
            CHECK(got.body == c.body);
        }
    }
}

TEST(empty_and_malformed_size_lines) {
    struct Case { std::string text; std::size_t consumed; };
    const Case cases[] = {
        {"\r\n0\r\n\r\n", 0}, {"2\r\nab\r\n\r\n", 7}, {";ext\r\n", 0}, {" 5\r\nhello\r\n", 0},
        {"0x5\r\n", 1}, {"-1\r\n", 0}, {"5g\r\n", 1}, {"\n", 0}, {"\t\r\n", 0},
    };
    for (const Case& c : cases) {
        for (std::size_t cut = 0; cut <= c.text.size(); ++cut) {
            Outcome got = run(c.text, {cut});
            CHECK_EQ(got.consumed, c.consumed);
            CHECK(got.error == Err::BadSize);
            CHECK(!got.done);
        }
    }
}

TEST(blanks_only_after_the_digits) {
    CHECK(run("1 \t \r\nx\r\n0\t;e\r\n\r\n", {}).done);
    CHECK(run("1 ;e x\r\nx\r\n0\r\n\r\n", {}).done);
    struct Case { std::string text; std::size_t consumed; };
    const Case cases[] = {{"1 2\r\nx", 2}, {"1\t0\r\n", 2}, {"a  f\r\n", 3}, {"1 x\r\n", 2}, {"2 \n", 2}, {"1 \t1;e\r\n", 3}};
    for (const Case& c : cases) {
        Outcome got = run(c.text, {});
        CHECK_EQ(got.consumed, c.consumed);
        CHECK(got.error == Err::BadSize);
        CHECK(got.body.empty());
    }
}

TEST(sizes_above_the_limit) {
    ChunkDecoder::Limits small;
    small.max_chunk = 0x20;
    CHECK(run("20\r\n0123456789abcdef0123456789abcdef\r\n0\r\n\r\n", {}, small).done);
    Outcome over = run("21\r\nxxxx", {}, small);
    CHECK_EQ(over.consumed, std::size_t(1));
    CHECK(over.error == Err::ChunkTooLarge);
    Outcome zeros = run("000000000000000000000000000020\r\n0123456789abcdef0123456789abcdef\r\n0\r\n\r\n", {7}, small);
    CHECK(zeros.done);
    CHECK_EQ(zeros.body.size(), std::size_t(32));
    Outcome three = run("100\r\n", {}, small);
    CHECK_EQ(three.consumed, std::size_t(2));
    CHECK(three.error == Err::ChunkTooLarge);
    ChunkDecoder d;
    CHECK_EQ(d.feed("1000000\r\n"), std::size_t(9));
    ChunkDecoder e;
    CHECK_EQ(e.feed("1000001\r\n"), std::size_t(6));
    CHECK(e.error() == Err::ChunkTooLarge);
}

TEST(sizes_that_overflow_64_bits) {
    const char* huge[] = {"10000000000000005\r\nhello\r\n0\r\n\r\n", "0FFFFFFFFFFFFFFFFF\r\n", "100000000000000000000000000000003\r\nabc\r\n"};
    for (const char* text : huge) {
        Outcome got = run(text, {});
        CHECK(got.error == Err::ChunkTooLarge);
        CHECK_EQ(got.consumed, std::size_t(7));
        CHECK(got.body.empty());
    }
    ChunkDecoder::Limits wide;
    wide.max_chunk = ~std::uint64_t(0);
    wide.max_body = 4;
    Outcome wrapped = run("10000000000000005\r\nhello\r\n0\r\n\r\n", {}, wide);
    CHECK(wrapped.error == Err::ChunkTooLarge);
    CHECK_EQ(wrapped.consumed, std::size_t(16));
    Outcome full = run("FFFFFFFFFFFFFFFF\r\nhello", {}, wide);
    CHECK(full.error == Err::BodyTooLarge);
    CHECK_EQ(full.consumed, std::size_t(22));
    CHECK(full.body == "hell");
    const std::uint64_t top = ~std::uint64_t(0);
    std::uint64_t v = 0x0FFFFFFFFFFFFFFFull;
    CHECK(push_hex_digit(v, 15, top));
    CHECK_EQ(v, top);
    CHECK(!push_hex_digit(v, 0, top));
    CHECK_EQ(v, top);
    v = 0x1000000000000000ull;
    CHECK(!push_hex_digit(v, 5, top));
    CHECK(!push_hex_digit(v, 0, top));
    CHECK_EQ(v, 0x1000000000000000ull);
    v = 0x0FFFFFFFFFFFFFFFull;
    CHECK(!push_hex_digit(v, 15, top - 1));
    CHECK(push_hex_digit(v, 14, top - 1));
    v = 0;
    CHECK(push_hex_digit(v, 0, 0));
    CHECK(!push_hex_digit(v, 1, 0));
    v = 1;
    CHECK(push_hex_digit(v, 0, 16));
    CHECK(!push_hex_digit(v, 0, 255));
    CHECK_EQ(v, std::uint64_t(16));
    for (char c = 'A'; c <= 'F'; ++c) CHECK_EQ(hex_digit(c), 10 + (c - 'A'));
    CHECK_EQ(hex_digit('G'), -1);
    CHECK_EQ(hex_digit('/'), -1);
    CHECK_EQ(hex_digit(':'), -1);
    CHECK_EQ(hex_digit('`'), -1);
}

TEST(the_trailer_limit_is_exact) {
    ChunkDecoder::Limits limits;
    limits.max_trailer_bytes = 10;
    CHECK(run("0\r\nabcde\r\nfghij\r\n\r\n", {}, limits).done);
    for (std::size_t cut = 0; cut <= 19; ++cut) {
        Outcome got = run("0\r\nabcde\r\nfghijk\r\n\r\n", {cut}, limits);
        CHECK_EQ(got.consumed, std::size_t(15));
        CHECK(got.error == Err::TrailerTooLarge);
        CHECK(got.trailers == (std::vector<std::string>{"abcde"}));
    }
    Outcome first = run("0\r\n0123456789\r\nx\r\n\r\n", {}, limits);
    CHECK_EQ(first.consumed, std::size_t(15));
    CHECK(first.error == Err::TrailerTooLarge);
    std::string big = "0\r\n" + std::string(1024, 't') + "\r\n\r\n";
    CHECK(run(big, {500}).done);
    std::string too_big = "0\r\n" + std::string(1000, 't') + "\r\n" + std::string(25, 'u') + "\r\n\r\n";
    Outcome got = run(too_big, {700, 1010});
    CHECK_EQ(got.consumed, std::size_t(3 + 1000 + 2 + 24));
    CHECK(got.error == Err::TrailerTooLarge);
    limits.max_trailer_bytes = 0;
    CHECK(run("0\r\n\r\n", {}, limits).done);
    CHECK_EQ(run("0\r\nx\r\n\r\n", {}, limits).consumed, std::size_t(3));
}

TEST(the_body_limit_is_exact) {
    ChunkDecoder::Limits limits;
    limits.max_body = 8;
    CHECK(run("5\r\nhello\r\n3\r\nabc\r\n0\r\n\r\n", {}, limits).done);
    std::string text = "5\r\nhello\r\n5\r\nabcde\r\n0\r\n\r\n";
    for (std::size_t cut = 0; cut <= text.size(); ++cut) {
        Outcome got = run(text, {cut}, limits);
        CHECK_EQ(got.consumed, std::size_t(16));
        CHECK(got.error == Err::BodyTooLarge);
        CHECK(got.body == "helloabc");
    }
    limits.max_body = 0;
    CHECK(run("0\r\n\r\n", {}, limits).done);
    CHECK_EQ(run("1\r\nx\r\n", {}, limits).consumed, std::size_t(3));
}

TEST(bytes_after_the_message_are_left_alone) {
    std::string two = "3\r\nabc\r\n0\r\n\r\n4\r\nwxyz\r\n0\r\n\r\n";
    ChunkDecoder d;
    CHECK_EQ(d.feed(two), std::size_t(13));
    CHECK(d.done());
    CHECK_EQ(d.feed(two.substr(13)), std::size_t(0));
    CHECK_EQ(d.feed("anything"), std::size_t(0));
    CHECK(d.done());
    CHECK(d.body() == "abc");
    d.reset();
    CHECK_EQ(d.feed(two.substr(13)), std::size_t(14));
    CHECK(d.body() == "wxyz");
    for (std::size_t cut = 0; cut <= two.size(); ++cut) {
        Outcome got = run(two, {cut});
        CHECK_EQ(got.consumed, std::size_t(13));
        CHECK(got.done);
        CHECK(got.body == "abc");
    }
}

TEST(a_failed_decoder_stays_failed) {
    ChunkDecoder d;
    CHECK_EQ(d.feed("2\r\nab\r\n!"), std::size_t(7));
    CHECK(d.failed());
    CHECK_EQ(d.feed("0\r\n\r\n"), std::size_t(0));
    CHECK_EQ(d.feed(""), std::size_t(0));
    CHECK(d.error() == Err::BadSize);
    CHECK(d.body() == "ab");
    CHECK(!d.done());
    ChunkDecoder::Limits limits;
    limits.max_chunk = 4;
    ChunkDecoder e(limits);
    CHECK_EQ(e.feed("5\r\n"), std::size_t(0));
    e.reset();
    CHECK_EQ(e.feed("4\r\nabcd\r\n5"), std::size_t(9));
    CHECK(e.error() == Err::ChunkTooLarge);
    CHECK(e.body() == "abcd");
}

TEST(random_messages_random_cuts) {
    std::mt19937 gen(31337);
    for (int round = 0; round < 300; ++round) {
        std::string text, body;
        std::vector<std::string> trailers;
        int chunks = static_cast<int>(gen() % 6);
        for (int c = 0; c < chunks; ++c) {
            std::size_t len = 1 + gen() % 40;
            std::string data;
            for (std::size_t k = 0; k < len; ++k) data.push_back("ab\r\n;0 \t"[gen() % 8]);
            char size[32];
            std::snprintf(size, sizeof(size), gen() % 2 ? "%zx" : "%03zX", len);
            text += size;
            if (gen() % 3 == 0) text += " \t";
            if (gen() % 3 == 0) text += ";q=\t1; r";
            text += "\r\n" + data + "\r\n";
            body += data;
        }
        text += "0\r\n";
        for (unsigned t = gen() % 3; t > 0; --t) {
            trailers.push_back("K" + std::to_string(t) + ": v;\t ");
            text += trailers.back() + "\r\n";
        }
        text += "\r\n";
        std::vector<std::size_t> cuts;
        for (std::size_t i = 1; i < text.size(); ++i) {
            if (gen() % 4 == 0) cuts.push_back(i);
        }
        Outcome got = run(text + "NEXT", cuts);
        CHECK_EQ(got.consumed, text.size());
        CHECK(got.done);
        CHECK(got.body == body);
        CHECK(got.trailers == trailers);
    }
}

TEST_MAIN

