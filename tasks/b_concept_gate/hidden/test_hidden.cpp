#include <array>
#include <cstdint>
#include <list>
#include <ranges>
#include <string>
#include <vector>

#include "encode.hpp"
#include "mini_test.hpp"

namespace client {
struct Tag {
    const char* to_text() const { return "tag"; }
};
}  // namespace client

struct Plain {
    std::string to_text() const { return "plain"; }
};

TEST(small_and_large_integers) {
    CHECK(encode(std::uint8_t(5)) == "u5");
    CHECK(encode(static_cast<long long>(-9)) == "i-9");
    CHECK(encode(18446744073709551615ull) == "u18446744073709551615");
}

TEST(string_elements) {
    std::vector<std::string> v{"a", "b"};
    CHECK(encode(v) == "[s:a,s:b]");
    const std::array<const char*, 2> p{"x", "y"};
    CHECK(encode(p) == "[s:x,s:y]");
}

TEST(nested_ranges) {
    const std::vector<std::vector<int>> v{{1}, {}, {2, 3}};
    CHECK(encode(v) == "[[i1],[],[i2,i3]]");
    std::list<std::vector<double>> l{{0.5}};
    CHECK(encode(l) == "[[f0.50]]");
}

TEST(c_array_of_doubles_and_bools) {
    const double a[2] = {2.0, 0.0};
    CHECK(encode(a) == "[f2.00,f0.00]");
    const std::vector<bool> b{true, false};
    CHECK(encode(b) == "[true,false]");
}

TEST(to_text_any_convertible_return) {
    const client::Tag t;
    CHECK(encode(t) == "t:tag");
    CHECK(encode(Plain{}) == "t:plain");
}

TEST(to_text_objects_as_elements) {
    const std::vector<client::Tag> v(2);
    CHECK(encode(v) == "[t:tag,t:tag]");
    const std::array<Plain, 1> a{};
    CHECK(encode(a) == "[t:plain]");
}

TEST(views_as_lvalues_and_rvalues) {
    const std::vector<int> v{1, 2, 3, 4, 5};
    auto odd = v | std::views::filter([](int x) { return x % 2 != 0; });
    CHECK(encode(odd) == "[i1,i3,i5]");
    CHECK(encode(std::views::iota(1, 3)) == "[i1,i2]");
    const std::vector<double> d{1.0, 2.0};
    CHECK(encode(d | std::views::filter([](double x) { return x > 1.5; })) == "[f2.00]");
}

TEST(rvalue_and_const_containers) {
    CHECK(encode(std::vector<int>{4}) == "[i4]");
    const std::vector<unsigned> u{1u};
    CHECK(encode(u) == "[u1]");
    CHECK(encode(std::string("z")) == "s:z");
}

TEST_MAIN
