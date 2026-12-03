#include <string>

#include "b64.hpp"
#include "mini_test.hpp"

static Bytes bytes(const std::string& s) { return Bytes(s.begin(), s.end()); }

TEST(encodes_the_rfc_examples) {
    CHECK_EQ(b64_encode(bytes("")), std::string(""));
    CHECK_EQ(b64_encode(bytes("f")), std::string("Zg=="));
    CHECK_EQ(b64_encode(bytes("fo")), std::string("Zm8="));
    CHECK_EQ(b64_encode(bytes("foo")), std::string("Zm9v"));
    CHECK_EQ(b64_encode(bytes("foob")), std::string("Zm9vYg=="));
    CHECK_EQ(b64_encode(bytes("fooba")), std::string("Zm9vYmE="));
    CHECK_EQ(b64_encode(bytes("foobar")), std::string("Zm9vYmFy"));
}

TEST(encoded_length_rounds_up_to_groups) {
    CHECK_EQ(b64_encoded_length(0), std::size_t(0));
    CHECK_EQ(b64_encoded_length(1), std::size_t(4));
    CHECK_EQ(b64_encoded_length(3), std::size_t(4));
    CHECK_EQ(b64_encoded_length(4), std::size_t(8));
    CHECK_EQ(b64_encoded_length(300), std::size_t(400));
}

TEST(decodes_text_without_padding) {
    CHECK(b64_decode("Zm9v") == bytes("foo"));
    CHECK(b64_decode("Zm9vYmFy") == bytes("foobar"));
    CHECK(b64_decode("") == Bytes{});
    CHECK_EQ(*b64_decoded_length("Zm9vYmFy"), std::size_t(6));
}

TEST(rejects_bad_lengths_and_symbols) {
    CHECK(!b64_decode("Zm9").has_value());
    CHECK(!b64_decode("Zm9vY").has_value());
    CHECK(!b64_decode("Zm9*").has_value());
    CHECK(!b64_decode("Zm 9").has_value());
    CHECK(!b64_decoded_length("Z").has_value());
}

TEST(decode_into_checks_the_room) {
    Bytes buf(3);
    CHECK(!b64_decode_into("Zm9v", buf.data(), 2).has_value());
    auto n = b64_decode_into("Zm9v", buf.data(), 3);
    CHECK(n.has_value());
    CHECK_EQ(*n, std::size_t(3));
    CHECK(buf == bytes("foo"));
}

TEST(decodes_padded_text) {
    CHECK(b64_decode("Zm8=") == bytes("fo"));
    CHECK(b64_decode("Zg==") == bytes("f"));
    CHECK(b64_decode("Zm9vYg==") == bytes("foob"));
    CHECK_EQ(*b64_decoded_length("Zm9vYmE="), std::size_t(5));
}

TEST_MAIN

