#include <cstdio>
#include <string>
#include <vector>

#include "codec.hpp"
#include "mini_test.hpp"

static std::string expected_digest(const std::string& text) {
    std::uint32_t h = 2166136261u;
    for (unsigned char c : text) h = (h ^ c) * 16777619u;
    char buf[16];
    std::snprintf(buf, sizeof buf, "%08x", h);
    return buf;
}

TEST(hex_codec_found) {
    CodecFn fn = find_codec("hex");
    CHECK(fn != nullptr);
    CHECK(fn("AZ") == "415a");
}

TEST(rev_codec_found) {
    CodecFn fn = find_codec("rev");
    CHECK(fn != nullptr);
    CHECK(fn("abc") == "cba");
}

TEST(rot13_codec_found) {
    CodecFn fn = find_codec("rot13");
    CHECK(fn != nullptr);
    CHECK(fn("Hello") == "Uryyb");
}

TEST(names_sorted) { CHECK(codec_names() == (std::vector<std::string>{"hex", "rev", "rot13"})); }

TEST(describe_uses_lower_case_digest) {
    for (const std::string name : {"hex", "rev", "rot13"}) {
        CHECK(describe_codec(name) == name + ":" + expected_digest(name));
    }
}

TEST(unknown_codec_is_null) { CHECK(find_codec("nope") == nullptr); }

TEST_MAIN
