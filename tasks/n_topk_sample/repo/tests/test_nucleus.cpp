#include "mini_test.hpp"
#include "nucleus.hpp"

TEST(top_k_keeps_largest_and_rescales) {
    std::vector<double> out = top_k_filter({0.1, 0.4, 0.2, 0.3}, 2);
    CHECK_EQ(out[0], 0.0);
    CHECK_NEAR(out[1], 4.0 / 7.0, 1e-12);
    CHECK_EQ(out[2], 0.0);
    CHECK_NEAR(out[3], 3.0 / 7.0, 1e-12);
}

TEST(top_k_larger_than_the_vocabulary) {
    std::vector<double> out = top_k_filter({0.25, 0.25, 0.5}, 5);
    CHECK_NEAR(out[0], 0.25, 1e-12);
    CHECK_NEAR(out[1], 0.25, 1e-12);
    CHECK_NEAR(out[2], 0.5, 1e-12);
}

TEST(top_p_keeps_the_crossing_entry) {
    std::vector<double> out = top_p_filter({0.5, 0.3, 0.2}, 0.7);
    CHECK_NEAR(out[0], 0.625, 1e-12);
    CHECK_NEAR(out[1], 0.375, 1e-12);
    CHECK_EQ(out[2], 0.0);
}

TEST(top_p_one_keeps_everything) {
    std::vector<double> out = top_p_filter({0.5, 0.25, 0.25}, 1.0);
    CHECK_NEAR(out[0], 0.5, 1e-12);
    CHECK_NEAR(out[1], 0.25, 1e-12);
    CHECK_NEAR(out[2], 0.25, 1e-12);
}

TEST(top_p_stops_exactly_at_the_threshold) {
    std::vector<double> out = top_p_filter({0.5, 0.25, 0.125, 0.125}, 0.75);
    CHECK_NEAR(out[0], 2.0 / 3.0, 1e-12);
    CHECK_NEAR(out[1], 1.0 / 3.0, 1e-12);
    CHECK_EQ(out[2], 0.0);
    CHECK_EQ(out[3], 0.0);
}

TEST(sample_index_walks_the_cdf) {
    const std::vector<double> w{0.25, 0.25, 0.5};
    CHECK_EQ(sample_index(w, 0.1), std::size_t(0));
    CHECK_EQ(sample_index(w, 0.3), std::size_t(1));
    CHECK_EQ(sample_index(w, 0.9), std::size_t(2));
}

TEST_MAIN
