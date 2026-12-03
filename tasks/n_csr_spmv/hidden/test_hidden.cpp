#include <random>
#include <set>
#include <stdexcept>
#include <utility>

#include "csr.hpp"
#include "mini_test.hpp"

using Dense = std::vector<std::vector<double>>;

struct Model {
    std::vector<Triplet> entries;
    Dense dense;
};

static Model random_model(std::size_t rows, std::size_t cols, std::size_t count, unsigned seed) {
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> value(-1.0, 1.0);
    Model m;
    m.dense.assign(rows, std::vector<double>(cols, 0.0));
    for (std::size_t i = 0; i < count; ++i) {
        std::size_t r = gen() % rows, c = gen() % cols;
        double v = value(gen);
        m.entries.push_back({r, c, v});
        m.dense[r][c] += v;
    }
    return m;
}

static void check_matches(const Csr& a, const Dense& d) {
    for (std::size_t r = 0; r < d.size(); ++r) {
        for (std::size_t c = 0; c < d[r].size(); ++c) CHECK_NEAR(a.at(r, c), d[r][c], 1e-12);
    }
}

static std::vector<double> random_vector(std::size_t n, unsigned seed) {
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> value(-2.0, 2.0);
    std::vector<double> v(n);
    for (double& x : v) x = value(gen);
    return v;
}

TEST(tall_random_matches_dense) {
    Model m = random_model(37, 11, 300, 1);
    check_matches(Csr(37, 11, m.entries), m.dense);
}

TEST(wide_random_matches_dense) {
    Model m = random_model(11, 37, 300, 2);
    check_matches(Csr(11, 37, m.entries), m.dense);
}

TEST(storage_rows_sorted_and_unique) {
    Model m = random_model(23, 17, 400, 3);
    Csr a(23, 17, m.entries);
    std::set<std::pair<std::size_t, std::size_t>> distinct;
    for (const Triplet& e : m.entries) distinct.insert({e.row, e.col});
    CHECK_EQ(a.nnz(), distinct.size());
    CHECK_EQ(a.row_ptr().size(), std::size_t(24));
    CHECK_EQ(a.row_ptr().back(), a.nnz());
    for (std::size_t r = 0; r < 23; ++r) {
        for (std::size_t k = a.row_ptr()[r] + 1; k < a.row_ptr()[r + 1]; ++k) {
            CHECK(a.col_idx()[k - 1] < a.col_idx()[k]);
        }
    }
}

TEST(multiply_both_ways_rectangular) {
    for (auto [rows, cols] : {std::pair<std::size_t, std::size_t>{40, 9}, {9, 40}}) {
        Model m = random_model(rows, cols, 200, 4);
        Csr a(rows, cols, m.entries);
        std::vector<double> x = random_vector(cols, 5), z = random_vector(rows, 6);
        std::vector<double> y = a.multiply(x), w = a.multiply_transpose(z);
        CHECK_EQ(w.size(), cols);
        for (std::size_t r = 0; r < rows; ++r) {
            double expect = 0.0;
            for (std::size_t c = 0; c < cols; ++c) expect += m.dense[r][c] * x[c];
            CHECK_NEAR(y[r], expect, 1e-9);
        }
        for (std::size_t c = 0; c < cols; ++c) {
            double expect = 0.0;
            for (std::size_t r = 0; r < rows; ++r) expect += m.dense[r][c] * z[r];
            CHECK_NEAR(w[c], expect, 1e-9);
        }
    }
}

TEST(transpose_tall) {
    Model m = random_model(31, 7, 150, 7);
    Csr t = Csr(31, 7, m.entries).transpose();
    CHECK_EQ(t.rows(), std::size_t(7));
    CHECK_EQ(t.cols(), std::size_t(31));
    for (std::size_t r = 0; r < 31; ++r) {
        for (std::size_t c = 0; c < 7; ++c) CHECK_NEAR(t.at(c, r), m.dense[r][c], 1e-12);
    }
}

TEST(transpose_wide_round_trip) {
    Model m = random_model(7, 31, 150, 8);
    Csr t = Csr(7, 31, m.entries).transpose();
    CHECK_EQ(t.rows(), std::size_t(31));
    for (std::size_t r = 0; r < 31; ++r) {
        for (std::size_t k = t.row_ptr()[r] + 1; k < t.row_ptr()[r + 1]; ++k) {
            CHECK(t.col_idx()[k - 1] < t.col_idx()[k]);
        }
    }
    check_matches(t.transpose(), m.dense);
}

TEST(rejects_bad_input) {
    int threw = 0;
    try {
        Csr(2, 3, {{0, 3, 1.0}});
    } catch (const std::out_of_range&) {
        ++threw;
    }
    try {
        Csr(2, 3, {{2, 0, 1.0}});
    } catch (const std::out_of_range&) {
        ++threw;
    }
    Csr a(2, 3, {{1, 2, 1.0}});
    try {
        a.multiply({1.0, 2.0});
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    try {
        a.multiply_transpose({1.0, 2.0, 3.0});
    } catch (const std::invalid_argument&) {
        ++threw;
    }
    CHECK_EQ(threw, 4);
}

TEST(empty_rows_and_no_entries) {
    Csr a(5, 2, {{4, 1, 2.0}, {4, 1, 3.0}});
    CHECK_EQ(a.nnz(), std::size_t(1));
    CHECK_EQ(a.at(4, 1), 5.0);
    CHECK_EQ(a.multiply({1.0, 1.0})[4], 5.0);
    Csr none(3, 6, {});
    CHECK_EQ(none.nnz(), std::size_t(0));
    CHECK_EQ(none.transpose().rows(), std::size_t(6));
    CHECK_EQ(none.multiply_transpose({1.0, 1.0, 1.0}).size(), std::size_t(6));
}

TEST_MAIN
