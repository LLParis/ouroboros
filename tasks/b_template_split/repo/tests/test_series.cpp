#include <cstddef>
#include <stdexcept>
#include <string>

#include "mini_test.hpp"
#include "series.hpp"

TEST(add_and_count) {
    Series<int> s;
    CHECK_EQ(s.count(), std::size_t(0));
    s.add(4);
    s.add(9);
    CHECK_EQ(s.count(), std::size_t(2));
    CHECK_EQ(s.at(1), 9);
}

TEST(mean_of_numbers) {
    Series<int> whole;
    whole.add(1);
    whole.add(2);
    CHECK_NEAR(whole.mean(), 1.5, 1e-12);
    Series<double> real;
    real.add(0.5);
    real.add(2.5);
    real.add(3.0);
    CHECK_NEAR(real.mean(), 2.0, 1e-12);
}

TEST(largest_sample) {
    Series<int> s;
    s.add(3);
    s.add(11);
    s.add(7);
    CHECK_EQ(s.largest(), 11);
    Series<std::string> words;
    words.add("kiwi");
    words.add("plum");
    words.add("date");
    CHECK(words.largest() == "plum");
}

TEST(as_converts) {
    Series<double> real;
    real.add(1.75);
    real.add(4.25);
    const Series<int> whole = real.as<int>();
    CHECK_EQ(whole.count(), std::size_t(2));
    CHECK_EQ(whole.at(0), 1);
    CHECK_EQ(whole.at(1), 4);
}

TEST(summary_text) {
    Series<int> s;
    s.add(1);
    s.add(2);
    s.add(3);
    CHECK(s.summary() == "3 samples, mean 2.00");
    CHECK(two_decimals(2.5) == "2.50");
}

TEST(at_checks_range) {
    Series<double> s;
    s.add(1.0);
    bool threw = false;
    try {
        s.at(1);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST_MAIN
