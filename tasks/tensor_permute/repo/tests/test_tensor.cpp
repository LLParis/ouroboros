#include "mini_test.hpp"
#include "tensor.hpp"

static Tensor counting(std::vector<std::size_t> shape) {
    Tensor t(shape);
    std::vector<std::size_t> index(shape.size(), 0);
    double value = 0.0;
    while (true) {
        t.at(index) = value++;
        std::size_t i = shape.size();
        while (i-- > 0) {
            if (++index[i] < shape[i]) break;
            index[i] = 0;
            if (i == 0) return t;
        }
    }
}

TEST(transpose_matrix) {
    Tensor m = counting({2, 3});
    Tensor t = m.permute({1, 0});
    CHECK_EQ(t.shape()[0], std::size_t(3));
    CHECK_EQ(t.at({2, 1}), m.at({1, 2}));
}

TEST(permute_identity) {
    Tensor m = counting({2, 3, 4});
    Tensor t = m.permute({0, 1, 2});
    CHECK_EQ(t.at({1, 2, 3}), m.at({1, 2, 3}));
}

TEST(permute_cycle_rank3) {
    Tensor m = counting({2, 3, 4});
    Tensor t = m.permute({2, 0, 1});
    CHECK_EQ(t.shape()[0], std::size_t(4));
    CHECK_EQ(t.at({3, 1, 2}), m.at({1, 2, 3}));
}

TEST(contract_matrix_vector) {
    Tensor m = counting({2, 3});
    Tensor v = counting({3});
    Tensor r = m.contract(v, 1, 0);
    CHECK_EQ(r.at({0}), 5.0);
    CHECK_EQ(r.at({1}), 14.0);
}

TEST(contract_axis_mismatch) {
    Tensor a = counting({2, 4});
    Tensor b = counting({3, 2});
    Tensor r = a.contract(b, 0, 1);
    CHECK_EQ(r.rank(), std::size_t(2));
    CHECK_EQ(r.shape()[0], std::size_t(4));
    CHECK_EQ(r.shape()[1], std::size_t(3));
    CHECK_EQ(r.at({1, 2}), 1.0 * 4.0 + 5.0 * 5.0);
}

TEST_MAIN
