#include <string>
#include <vector>

#include "mini_test.hpp"
#include "quant.hpp"

namespace client {
struct Tag {
    int v;
};
inline std::string label(const Tag& tag) { return "#" + std::to_string(tag.v); }
struct Tags : SeqOps<Tags> {
    using value_type = Tag;
    std::size_t size() const { return 2; }
    Tag get(std::size_t i) const { return Tag{static_cast<int>(i) + 7}; }
};
}  // namespace client

struct Squares : SeqOps<Squares> {
    using value_type = int;
    std::size_t size() const { return 4; }
    int get(std::size_t i) const { return static_cast<int>(i * i); }
};

TEST(halves_go_up_for_any_step) {
    Quantized<double> q(0.25);
    q.push(1.125);
    q.push(-0.3);
    CHECK_EQ(q.get(0), 1.25);
    CHECK_EQ(q.get(1), -0.25);
    Quantized<int> w(4);
    w.push(6);
    w.push(-9);
    CHECK_EQ(w.get(0), 8);
    CHECK_EQ(w.get(1), -8);
}

TEST(float_elements) {
    Quantized<float> q(0.5f);
    q.push(1.3f);
    CHECK_EQ(q.first(), 1.5f);
    CHECK(q.describe() == "1.50");
    CHECK(q.all_as<int>() == std::vector<int>{1});
}

TEST(step_is_visible) { CHECK_EQ(Quantized<int>(3).step(), 3); }

TEST(client_sequence_of_ints) {
    const Squares s;
    CHECK_EQ(s.first(), 0);
    CHECK_EQ(s.last(), 9);
    CHECK_EQ(peak(s), 9);
    CHECK_EQ(s.get_as<float>(2), 4.0f);
    CHECK(s.describe() == "0, 1, 4, 9");
}

TEST(client_element_type_uses_its_own_label) {
    const client::Tags t;
    CHECK_EQ(t.last().v, 8);
    CHECK(t.describe() == "#7, #8");
}

TEST(int_describe_has_no_decimals) {
    Quantized<int> q(100);
    q.push(149);
    q.push(150);
    CHECK(q.describe() == "100, 200");
    CHECK(q.all_as<double>() == (std::vector<double>{100.0, 200.0}));
}

TEST_MAIN
