#include "einsum.hpp"
#include "mini_test.hpp"

static Tensor counting(std::vector<std::size_t> shape) {
    Tensor t(std::move(shape));
    for (std::size_t i = 0; i < t.data.size(); ++i) t.data[i] = double(i + 1);
    return t;
}

TEST(matrix_product) {
    Tensor r = einsum("ij,jk->ik", counting({2, 3}), counting({3, 2}));
    CHECK_EQ(r.shape[0], std::size_t(2));
    CHECK_EQ(r.shape[1], std::size_t(2));
    CHECK_EQ(r.at({0, 0}), 22.0);
    CHECK_EQ(r.at({1, 1}), 64.0);
}

TEST(inner_product) {
    Tensor r = einsum("i,i->", counting({3}), counting({3}));
    CHECK_EQ(r.shape.size(), std::size_t(0));
    CHECK_EQ(r.at({}), 14.0);
}

TEST(output_axes_in_written_order) {
    Tensor p = einsum("ij,jk->ik", counting({2, 3}), counting({3, 4}));
    Tensor r = einsum("ij,jk->ki", counting({2, 3}), counting({3, 4}));
    CHECK_EQ(r.shape[0], std::size_t(4));
    CHECK_EQ(r.shape[1], std::size_t(2));
    for (std::size_t i = 0; i < 2; ++i)
        for (std::size_t k = 0; k < 4; ++k) CHECK_EQ(r.at({k, i}), p.at({i, k}));
}

TEST(trace_times_vector) {
    Tensor r = einsum("ii,j->j", counting({3, 3}), counting({2}));
    CHECK_EQ(r.at({0}), 15.0);
    CHECK_EQ(r.at({1}), 30.0);
}

TEST(rank3_diagonal_into_output) {
    Tensor a = counting({2, 3, 2});
    Tensor r = einsum("iji,k->jik", a, counting({2}));
    CHECK_EQ(r.shape[0], std::size_t(3));
    CHECK_EQ(r.shape[1], std::size_t(2));
    CHECK_EQ(r.shape[2], std::size_t(2));
    CHECK_EQ(r.at({2, 1, 1}), a.at({1, 2, 1}) * 2.0);
    CHECK_EQ(r.at({1, 0, 0}), a.at({0, 1, 0}));
}

TEST_MAIN
