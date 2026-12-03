#include <string>
#include <vector>

#include "mini_test.hpp"
#include "quant.hpp"

struct Countdown : SeqOps<Countdown> {
    using value_type = int;
    int from;
    explicit Countdown(int start) : from(start) {}
    std::size_t size() const { return static_cast<std::size_t>(from); }
    int get(std::size_t i) const { return from - static_cast<int>(i); }
};

TEST(rounds_to_step) {
    Quantized<double> q(0.25);
    q.push(1.3);
    q.push(2.4);
    CHECK_EQ(q.get(0), 1.25);
    CHECK_EQ(q.get(1), 2.5);
}

TEST(rounds_whole_numbers) {
    Quantized<int> q(5);
    q.push(13);
    q.push(12);
    CHECK_EQ(q.get(0), 15);
    CHECK_EQ(q.get(1), 10);
}

TEST(first_and_last) {
    Quantized<double> q(0.5);
    q.push(1.1);
    q.push(3.9);
    CHECK_EQ(q.first(), 1.0);
    CHECK_EQ(q.last(), 4.0);
}

TEST(client_sequence) {
    const Countdown c(3);
    CHECK_EQ(c.first(), 3);
    CHECK_EQ(c.last(), 1);
    CHECK_EQ(c.get_as<double>(1), 2.0);
    CHECK(c.describe() == "3, 2, 1");
}

TEST(describe_by_element_type) {
    Quantized<double> d(0.25);
    d.push(1.3);
    d.push(2.4);
    CHECK(d.describe() == "1.25, 2.50");
    Quantized<int> i(5);
    i.push(13);
    i.push(12);
    CHECK(i.describe() == "15, 10");
}

TEST(all_as_converts) {
    Quantized<double> q(0.25);
    q.push(1.3);
    q.push(2.4);
    CHECK(q.all_as<int>() == (std::vector<int>{1, 2}));
}

TEST(peak_finds_largest) {
    Quantized<int> q(10);
    q.push(14);
    q.push(38);
    q.push(21);
    CHECK_EQ(peak(q), 40);
}

TEST_MAIN
