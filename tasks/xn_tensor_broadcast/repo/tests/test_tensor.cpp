#include <stdexcept>

#include "grad.hpp"
#include "mini_test.hpp"
#include "ops.hpp"
#include "tensor.hpp"

using Values = std::vector<double>;

static void expect_tensor(const Tensor& t, const Shape& shape, const Values& want) {
    CHECK(t.shape == shape);
    const Values got = to_vector(t);
    CHECK_EQ(got.size(), want.size());
    for (std::size_t e = 0; e < want.size(); ++e) CHECK_NEAR(got[e], want[e], 1e-12);
}

TEST(add_a_vector_to_every_row) {
    CHECK(broadcast_shapes({2, 3}, {3}) == Shape({2, 3}));
    const Tensor a = make_tensor({2, 3}, {1, 2, 3, 4, 5, 6});
    const Tensor b = make_tensor({3}, {10, 20, 30});
    expect_tensor(add(a, b), {2, 3}, {11, 22, 33, 14, 25, 36});
    expect_tensor(mul(b, a), {2, 3}, {10, 40, 90, 40, 100, 180});
}

TEST(transpose_is_a_view) {
    const Tensor a = make_tensor({2, 3}, {1, 2, 3, 4, 5, 6});
    const Tensor t = transpose(a, 0, 1);
    expect_tensor(t, {3, 2}, {1, 4, 2, 5, 3, 6});
    CHECK_NEAR(at(t, {2, 1}), 6.0, 0.0);
    CHECK(t.data == a.data);
}

TEST(slice_rows_and_columns) {
    const Tensor a = make_tensor({3, 2}, {1, 2, 3, 4, 5, 6});
    expect_tensor(slice(a, 0, 1, 3, 1), {2, 2}, {3, 4, 5, 6});
    expect_tensor(slice(a, 1, 1, 2, 1), {3, 1}, {2, 4, 6});
    CHECK_NEAR(at(slice(a, 0, 2, 3, 1), {0, 1}), 6.0, 0.0);
}

TEST(slice_every_other_element) {
    const Tensor v = make_tensor({6}, {0, 1, 2, 3, 4, 5});
    expect_tensor(slice(v, 0, 0, 6, 2), {3}, {0, 2, 4});
    expect_tensor(slice(v, 0, 0, 6, 3), {2}, {0, 3});
}

TEST(sum_over_one_axis) {
    const Tensor a = make_tensor({2, 3}, {1, 2, 3, 4, 5, 6});
    expect_tensor(sum(a, {0}, false), {3}, {5, 7, 9});
    expect_tensor(sum(a, {1}, true), {2, 1}, {6, 15});
    expect_tensor(sum(a, {}, false), {2, 3}, {1, 2, 3, 4, 5, 6});
}

TEST(add_backward_has_operand_shapes) {
    const Tensor a = make_tensor({2, 3}, {1, 2, 3, 4, 5, 6});
    const Tensor b = make_tensor({3}, {10, 20, 30});
    const Tensor g = make_tensor({2, 3}, {1, 2, 3, 10, 20, 30});
    const PairGrad pg = add_backward(a, b, g);
    expect_tensor(pg.da, {2, 3}, {1, 2, 3, 10, 20, 30});
    expect_tensor(pg.db, {3}, {11, 22, 33});
}

TEST(mul_backward_of_matrix_times_row) {
    const Tensor a = make_tensor({2, 3}, {1, 2, 3, 4, 5, 6});
    const Tensor b = make_tensor({3}, {10, 20, 30});
    const Tensor g = make_tensor({2, 3}, {1, 1, 1, 2, 2, 2});
    const PairGrad pg = mul_backward(a, b, g);
    expect_tensor(pg.da, {2, 3}, {10, 20, 30, 20, 40, 60});
    expect_tensor(pg.db, {3}, {9, 12, 15});
}

TEST(sum_backward_repeats_the_gradient) {
    expect_tensor(sum_backward(make_tensor({3}, {1, 2, 3}), {2, 3}, {0}, false), {2, 3}, {1, 2, 3, 1, 2, 3});
    expect_tensor(sum_backward(make_tensor({2, 1}, {5, 7}), {2, 3}, {1}, true), {2, 3}, {5, 5, 5, 7, 7, 7});
}

template <class Error, class Fn>
static int throws(Fn fn) {
    try {
        fn();
    } catch (const Error&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

TEST(rejects_bad_arguments) {
    const Tensor a = make_tensor({2, 3}, {1, 2, 3, 4, 5, 6});
    int n = 0;
    n += throws<std::invalid_argument>([&] { make_tensor({2, 2}, {1, 2, 3}); });
    n += throws<std::invalid_argument>([&] { add(a, make_tensor({2}, {1, 2})); });
    n += throws<std::invalid_argument>([&] { slice(a, 0, 0, 2, 0); });
    n += throws<std::invalid_argument>([&] { sum(a, {2}, false); });
    n += throws<std::out_of_range>([&] { at(a, {2, 0}); });
    CHECK_EQ(n, 5);
}

TEST_MAIN

