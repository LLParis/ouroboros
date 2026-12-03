#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "series.hpp"

double mean_length_elsewhere(const std::vector<std::string>& words);
std::string summary_elsewhere(const std::vector<long>& values);

namespace shop {
struct Money {
    long cents;
    explicit operator double() const { return static_cast<double>(cents) / 100.0; }
    friend bool operator<(const Money& a, const Money& b) { return a.cents < b.cents; }
};
}  // namespace shop

struct Ranked {
    int rank;
    char tag;
    friend bool operator<(const Ranked& a, const Ranked& b) { return a.rank < b.rank; }
};

template <typename S>
static bool throws_domain_error(const S& series, int which) {
    try {
        if (which == 0) {
            series.mean();
        } else {
            series.largest();
        }
    } catch (const std::domain_error&) {
        return true;
    }
    return false;
}

TEST(other_numeric_types) {
    Series<long> big;
    big.add(4000000000L);
    big.add(2L);
    CHECK_EQ(big.largest(), 4000000000L);
    CHECK_NEAR(big.mean(), 2000000001.0, 1e-6);
    Series<float> small;
    small.add(0.5f);
    small.add(1.0f);
    CHECK_NEAR(small.mean(), 0.75, 1e-9);
    CHECK(small.summary() == "2 samples, mean 0.75");
}

TEST(client_sample_type) {
    Series<shop::Money> till;
    till.add(shop::Money{250});
    till.add(shop::Money{1000});
    till.add(shop::Money{100});
    CHECK_EQ(till.largest().cents, 1000L);
    CHECK_NEAR(till.mean(), 4.5, 1e-12);
    CHECK(till.summary() == "3 samples, mean 4.50");
}

TEST(text_series_uses_lengths) {
    Series<std::string> words;
    words.add("pear");
    words.add("fig");
    words.add("apple");
    CHECK_NEAR(words.mean(), 4.0, 1e-12);
    CHECK(words.largest() == "pear");
    CHECK(words.summary() == "3 samples, mean 4.00");
    words.add("");
    CHECK(words.summary() == "4 samples, mean 3.00");
}

TEST(empty_series_rules) {
    const Series<int> none;
    CHECK(throws_domain_error(none, 0));
    CHECK(throws_domain_error(none, 1));
    CHECK(none.summary() == "no samples");
    const Series<std::string> no_words;
    CHECK(throws_domain_error(no_words, 0));
    CHECK(throws_domain_error(no_words, 1));
    CHECK(no_words.summary() == "no samples");
}

TEST(as_converts_each_sample) {
    Series<double> real;
    real.add(1.9);
    real.add(-2.5);
    real.add(3.0);
    const Series<int> whole = real.as<int>();
    CHECK_EQ(whole.count(), std::size_t(3));
    CHECK_EQ(whole.at(0), 1);
    CHECK_EQ(whole.at(1), -2);
    CHECK_EQ(whole.at(2), 3);
    const Series<float> back = whole.as<long>().as<float>();
    CHECK_EQ(back.at(1), -2.0f);
    CHECK(back.summary() == "3 samples, mean 0.67");
}

TEST(largest_is_the_earliest_of_equals) {
    Series<Ranked> s;
    s.add(Ranked{2, 'a'});
    s.add(Ranked{5, 'b'});
    s.add(Ranked{5, 'c'});
    s.add(Ranked{1, 'd'});
    CHECK_EQ(s.largest().tag, 'b');
    CHECK(&s.largest() == &s.at(1));
}

TEST(series_in_another_unit) {
    CHECK_NEAR(mean_length_elsewhere({"ab", "abcd"}), 3.0, 1e-12);
    CHECK(summary_elsewhere({10L, 20L, 40L}) == "3 samples, mean 23.33");
    CHECK(summary_elsewhere({}) == "no samples");
}

TEST(at_is_range_checked) {
    Series<std::string> words;
    words.add("one");
    CHECK(words.at(0) == "one");
    bool threw = false;
    try {
        words.at(1);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST_MAIN
