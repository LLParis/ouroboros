#include <ranges>
#include <string>
#include <vector>

#include "encode.hpp"
#include "mini_test.hpp"

struct Badge {
    std::string name;
    const std::string& to_text() const { return name; }
};

TEST(booleans) {
    bool off = false;
    CHECK(encode(true) == "true");
    CHECK(encode(off) == "false");
}

TEST(integers) {
    int n = -5;
    const short s = -2;
    CHECK(encode(n) == "i-5");
    CHECK(encode(s) == "i-2");
    CHECK(encode(5u) == "u5");
    CHECK(encode(std::size_t(7)) == "u7");
}

TEST(floats) {
    float f = 0.25f;
    CHECK(encode(1.5) == "f1.50");
    CHECK(encode(f) == "f0.25");
}

TEST(strings) {
    const std::string s = "x";
    CHECK(encode("hi") == "s:hi");
    CHECK(encode(s) == "s:x");
    CHECK(encode(std::string_view("v")) == "s:v");
}

TEST(int_container) {
    std::vector<int> v{1, -2};
    CHECK(encode(v) == "[i1,i-2]");
}

TEST(c_array) {
    int a[3] = {1, 2, 3};
    CHECK(encode(a) == "[i1,i2,i3]");
}

TEST(object_with_to_text) {
    const Badge b{"ok"};
    CHECK(encode(b) == "t:ok");
}

TEST(double_elements) {
    const std::vector<double> v{1.5, 0.0};
    CHECK(encode(v) == "[f1.50,f0.00]");
}

TEST(filtered_view) {
    const std::vector<int> v{1, 2, 3, 4};
    CHECK(encode(v | std::views::filter([](int x) { return x % 2 == 0; })) == "[i2,i4]");
}

TEST_MAIN
