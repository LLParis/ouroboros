#include <optional>
#include <random>
#include <string>

#include "b64.hpp"
#include "mini_test.hpp"

static Bytes bytes(const std::string& s) { return Bytes(s.begin(), s.end()); }

static const std::string kSymbols = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static std::string plain_encode(const Bytes& in) {
    std::string out;
    unsigned acc = 0;
    int bits = 0;
    for (unsigned char b : in) {
        acc = ((acc << 8) | b) & 0xFFFF;
        bits += 8;
        while (bits >= 6) {
            bits -= 6;
            out += kSymbols[(acc >> bits) & 63];
        }
    }
    if (bits > 0) out += kSymbols[(acc << (6 - bits)) & 63];
    while (out.size() % 4 != 0) out += '=';
    return out;
}

static std::optional<Bytes> plain_decode(const std::string& t) {
    if (t.size() % 4 != 0) return std::nullopt;
    std::size_t pad = 0;
    while (pad < 2 && pad < t.size() && t[t.size() - 1 - pad] == '=') ++pad;
    Bytes out;
    unsigned acc = 0;
    int bits = 0;
    for (std::size_t i = 0; i + pad < t.size(); ++i) {
        std::size_t v = t[i] == '\0' ? std::string::npos : kSymbols.find(t[i]);
        if (v == std::string::npos) return std::nullopt;
        acc = ((acc << 6) | static_cast<unsigned>(v)) & 0xFFFF;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<unsigned char>(acc >> bits));
        }
    }
    if ((acc & ((1u << bits) - 1)) != 0) return std::nullopt;
    return out;
}

TEST(round_trips_every_short_length) {
    for (std::size_t n = 0; n <= 64; ++n) {
        Bytes in(n);
        for (std::size_t i = 0; i < n; ++i) in[i] = static_cast<unsigned char>(i * 37 + n * 11);
        std::string text = b64_encode(in);
        CHECK_EQ(text.size(), b64_encoded_length(n));
        CHECK_EQ(text, plain_encode(in));
        CHECK(b64_decode(text) == in);
        CHECK(b64_decoded_length(text) == std::optional<std::size_t>(n));
    }
}

TEST(encodes_binary_bytes) {
    CHECK_EQ(b64_encode(Bytes{0xFF, 0xFF, 0xFF}), std::string("////"));
    CHECK_EQ(b64_encode(Bytes{0xFB, 0xFF}), std::string("+/8="));
    CHECK_EQ(b64_encode(Bytes{0x00}), std::string("AA=="));
    CHECK_EQ(b64_encode(Bytes{0x00, 0x00, 0x00}), std::string("AAAA"));
    CHECK(b64_decode("+/8=") == (Bytes{0xFB, 0xFF}));
    CHECK_EQ(b64_encode(nullptr, 0), std::string(""));
}

TEST(rejects_padding_in_the_wrong_place) {
    for (const char* text : {"Zg=a", "=Zg=", "Z===", "====", "Zm9v====", "Zg==Zg==", "Zm=v", "=", "==", "Zg=="}) {
        bool valid = std::string(text) == "Zg==";
        CHECK_EQ(b64_decode(text).has_value(), valid);
        CHECK_EQ(b64_decoded_length(text).has_value(), valid);
    }
}

TEST(rejects_nonzero_unused_bits) {
    CHECK(!b64_decode("Zh==").has_value());
    CHECK(!b64_decode("Zm9=").has_value());
    CHECK(!b64_decode("QR==").has_value());
    CHECK(!b64_decoded_length("Zm9vZh==").has_value());
    CHECK(b64_decode("QQ==") == bytes("A"));
    CHECK(b64_decode("Zm8=") == bytes("fo"));
}

TEST(rejects_bytes_outside_the_alphabet) {
    CHECK(!b64_decode("Zm9\xF6").has_value());
    CHECK(!b64_decode("\xDA\xED\xB9\xF6").has_value());
    CHECK(!b64_decode("Zm9\n").has_value());
    CHECK(!b64_decode("Zm9v\n").has_value());
    CHECK(!b64_decode("Zm9-").has_value());
    CHECK(!b64_decode("Zm9_").has_value());
    CHECK(!b64_decode(std::string("Zm9\0", 4)).has_value());
    CHECK(!b64_decoded_length("Z\xED==").has_value());
}

TEST(decode_into_never_writes_past_the_count) {
    Bytes one(1);
    auto n = b64_decode_into("Zg==", one.data(), 1);
    CHECK(n.has_value());
    CHECK_EQ(*n, std::size_t(1));
    CHECK(one[0] == 'f');
    Bytes guard(8, 0xEE);
    n = b64_decode_into("Zm8=", guard.data(), 8);
    CHECK(n.has_value());
    CHECK_EQ(*n, std::size_t(2));
    CHECK(guard == (Bytes{'f', 'o', 0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE}));
    Bytes five(5);
    n = b64_decode_into("Zm9vYmE=", five.data(), 5);
    CHECK(n.has_value());
    CHECK(five == bytes("fooba"));
}

TEST(decode_into_writes_nothing_on_failure) {
    Bytes buf(8, 0xEE);
    CHECK(!b64_decode_into("Zm9vYg==", buf.data(), 3).has_value());
    CHECK(!b64_decode_into("Zm9*", buf.data(), 8).has_value());
    CHECK(!b64_decode_into("Zm9vZh==", buf.data(), 8).has_value());
    CHECK(!b64_decode_into("Zg=a", buf.data(), 8).has_value());
    CHECK(buf == Bytes(8, 0xEE));
    auto n = b64_decode_into("", nullptr, 0);
    CHECK(n.has_value());
    CHECK_EQ(*n, std::size_t(0));
}

TEST(random_text_and_damaged_text_match_a_reference) {
    const char swaps[] = {'=', 'A', 'B', '/', '-', '_', ' ', '\xC1', '\0', 'h', '9'};
    std::mt19937 gen(64);
    for (int i = 0; i < 6000; ++i) {
        Bytes in(gen() % 14);
        for (unsigned char& b : in) b = static_cast<unsigned char>(gen());
        std::string text = b64_encode(in);
        CHECK_EQ(text, plain_encode(in));
        CHECK(b64_decode(text) == in);
        if (text.empty()) continue;
        std::string damaged = text;
        for (unsigned hits = 1 + gen() % 2; hits > 0; --hits) damaged[gen() % damaged.size()] = swaps[gen() % 11];
        if (gen() % 5 == 0) damaged.pop_back();
        std::optional<Bytes> want = plain_decode(damaged);
        CHECK(b64_decode(damaged) == want);
        CHECK_EQ(b64_decoded_length(damaged).has_value(), want.has_value());
    }
}

TEST_MAIN
