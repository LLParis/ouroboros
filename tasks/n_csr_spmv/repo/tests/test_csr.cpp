#include "csr.hpp"
#include "mini_test.hpp"

TEST(single_row_sorted) {
    Csr m(1, 4, {{0, 3, 3.0}, {0, 1, 1.0}, {0, 2, 2.0}});
    CHECK_EQ(m.nnz(), std::size_t(3));
    CHECK_EQ(m.col_idx()[0], std::size_t(1));
    CHECK_EQ(m.at(0, 3), 3.0);
}

TEST(rows_keep_their_entries) {
    Csr m(3, 3, {{0, 2, 1.0}, {0, 1, 2.0}, {1, 0, 3.0}, {2, 2, 4.0}, {2, 0, 5.0}});
    CHECK_EQ(m.at(0, 2), 1.0);
    CHECK_EQ(m.at(0, 1), 2.0);
    CHECK_EQ(m.at(1, 0), 3.0);
    CHECK_EQ(m.at(2, 2), 4.0);
    CHECK_EQ(m.at(2, 0), 5.0);
}

TEST(duplicates_before_other_rows) {
    Csr m(3, 4, {{0, 1, 1.0}, {0, 3, 2.0}, {0, 1, 3.0}, {1, 0, 4.0}, {1, 2, 5.0}, {2, 3, 6.0}, {2, 3, 7.0}});
    CHECK_EQ(m.nnz(), std::size_t(5));
    CHECK_EQ(m.at(0, 1), 4.0);
    CHECK_EQ(m.at(1, 0), 4.0);
    CHECK_EQ(m.at(1, 2), 5.0);
    CHECK_EQ(m.at(2, 3), 13.0);
}

TEST(multiply_wide) {
    Csr m(2, 3, {{1, 2, 2.0}, {0, 1, 3.0}, {1, 0, 1.0}});
    std::vector<double> y = m.multiply({1.0, 2.0, 3.0});
    CHECK_EQ(y[0], 6.0);
    CHECK_EQ(y[1], 7.0);
}

static Csr banded(std::size_t n) {
    std::vector<Triplet> entries;
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            if ((i + j) % 3 == 0) entries.push_back({i, j, double(i + 1)});
        }
    }
    return Csr(n, n, entries);
}

TEST(multiply_transpose_square) {
    const std::size_t n = 30;
    Csr m = banded(n);
    std::vector<double> x(n, 1.0);
    std::vector<double> y = m.multiply_transpose(x);
    for (std::size_t j = 0; j < n; ++j) {
        double expect = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            if ((i + j) % 3 == 0) expect += double(i + 1);
        }
        CHECK_EQ(y[j], expect);
    }
}

TEST(transpose_square) {
    Csr m(3, 3, {{0, 2, 1.0}, {2, 0, 5.0}, {1, 1, 2.0}});
    Csr t = m.transpose();
    CHECK_EQ(t.at(2, 0), 1.0);
    CHECK_EQ(t.at(0, 2), 5.0);
    CHECK_EQ(t.at(1, 1), 2.0);
}

TEST_MAIN
