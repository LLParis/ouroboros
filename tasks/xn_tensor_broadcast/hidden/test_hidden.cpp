#include <cstdint>
#include <stdexcept>

#include "grad.hpp"
#include "mini_test.hpp"
#include "ops.hpp"
#include "tensor.hpp"

using Values = std::vector<double>;

static void expect_tensor(const Tensor& t, const Shape& shape, const Values& want, double eps = 1e-12) {
    CHECK(t.shape == shape);
    const Values got = to_vector(t);
    CHECK_EQ(got.size(), want.size());
    for (std::size_t e = 0; e < want.size(); ++e) CHECK_NEAR(got[e], want[e], eps);
}

static Tensor counting(const Shape& shape) {
    Values v(numel(shape));
    for (std::size_t e = 0; e < v.size(); ++e) v[e] = double(e);
    return make_tensor(shape, v);
}

// Fixed scrambled values in [-1, 1).
static Tensor scrambled(const Shape& shape, std::uint64_t seed) {
    Values v(numel(shape));
    std::uint64_t s = seed * 2654435761ULL + 4242;
    for (double& x : v) {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        x = double((s >> 33) % 2000) / 1000.0 - 1.0;
    }
    return make_tensor(shape, v);
}

static double dot(const Tensor& a, const Tensor& b) {
    const Values x = to_vector(a), y = to_vector(b);
    double total = 0.0;
    for (std::size_t e = 0; e < x.size(); ++e) total += x[e] * y[e];
    return total;
}

// Central differences of loss() with respect to every buffer element of t.
template <class Loss>
static Values numeric_grad(Tensor& t, Loss loss) {
    Values g(t.data->size());
    for (std::size_t e = 0; e < g.size(); ++e) {
        const double keep = (*t.data)[e];
        (*t.data)[e] = keep + 1e-5;
        const double up = loss();
        (*t.data)[e] = keep - 1e-5;
        const double down = loss();
        (*t.data)[e] = keep;
        g[e] = (up - down) / 2e-5;
    }
    return g;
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

TEST(broadcast_shape_rules) {
    CHECK(broadcast_shapes({3, 1}, {1, 4}) == Shape({3, 4}));
    CHECK(broadcast_shapes({5, 1, 4}, {3, 1}) == Shape({5, 3, 4}));
    CHECK(broadcast_shapes({3, 1}, {5, 1, 4}) == Shape({5, 3, 4}));
    CHECK(broadcast_shapes({}, {2, 3}) == Shape({2, 3}));
    CHECK(broadcast_shapes({4}, {}) == Shape({4}));
    CHECK(broadcast_shapes({2, 3}, {2, 3}) == Shape({2, 3}));
    CHECK(broadcast_shapes({1}, {7, 1}) == Shape({7, 1}));
    CHECK(broadcast_shapes({0, 3}, {1, 3}) == Shape({0, 3}));
    int n = 0;
    n += throws<std::invalid_argument>([] { broadcast_shapes({2, 3}, {2}); });
    n += throws<std::invalid_argument>([] { broadcast_shapes({2, 3}, {3, 2}); });
    n += throws<std::invalid_argument>([] { broadcast_shapes({4, 2, 3}, {2, 2, 3}); });
    CHECK_EQ(n, 3);
}

TEST(reduced_shape_rules) {
    CHECK(reduced_shape({2, 3, 4}, {0, 2}, false) == Shape({3}));
    CHECK(reduced_shape({2, 3, 4}, {2, 0}, false) == Shape({3}));
    CHECK(reduced_shape({2, 3, 4}, {2, 0}, true) == Shape({1, 3, 1}));
    CHECK(reduced_shape({2, 3, 4}, {1}, false) == Shape({2, 4}));
    CHECK(reduced_shape({2, 3, 4}, {}, false) == Shape({2, 3, 4}));
    CHECK(reduced_shape({2, 3}, {1, 0}, false) == Shape({}));
    int n = 0;
    n += throws<std::invalid_argument>([] { reduced_shape({2, 3}, {2}, true); });
    n += throws<std::invalid_argument>([] { reduced_shape({2, 3}, {1, 1}, true); });
    CHECK_EQ(n, 2);
}

TEST(add_stretches_ones_on_both_sides) {
    const Tensor col = make_tensor({3, 1}, {1, 2, 3});
    const Tensor row = make_tensor({1, 4}, {10, 20, 30, 40});
    expect_tensor(add(col, row), {3, 4}, {11, 21, 31, 41, 12, 22, 32, 42, 13, 23, 33, 43});
    expect_tensor(mul(row, col), {3, 4}, {10, 20, 30, 40, 20, 40, 60, 80, 30, 60, 90, 120});
    const Tensor cube = add(make_tensor({2, 1, 2}, {1, 2, 3, 4}), make_tensor({3, 1}, {10, 20, 30}));
    expect_tensor(cube, {2, 3, 2}, {11, 12, 21, 22, 31, 32, 13, 14, 23, 24, 33, 34});
    expect_tensor(add(make_tensor({}, {5}), make_tensor({2}, {1, 2})), {2}, {6, 7});
}

TEST(expand_repeats_without_copying) {
    const Tensor col = make_tensor({3, 1}, {1, 2, 3});
    const Tensor e = expand(col, {2, 3, 4});
    CHECK(e.data == col.data);
    CHECK_EQ(e.data->size(), std::size_t(3));
    for (std::size_t i = 0; i < 2; ++i)
        for (std::size_t j = 0; j < 3; ++j)
            for (std::size_t k = 0; k < 4; ++k) CHECK_NEAR(at(e, {i, j, k}), double(j + 1), 0.0);
    (*col.data)[1] = 9.0;
    CHECK_NEAR(at(e, {1, 1, 3}), 9.0, 0.0);
    // Expanding a transposed view.
    const Tensor t = transpose(make_tensor({1, 3}, {4, 5, 6}), 0, 1);
    expect_tensor(expand(t, {3, 2}), {3, 2}, {4, 4, 5, 5, 6, 6});
    int n = 0;
    n += throws<std::invalid_argument>([&] { expand(col, {3}); });
    n += throws<std::invalid_argument>([&] { expand(col, {2, 4}); });
    n += throws<std::invalid_argument>([&] { expand(make_tensor({3, 4}, Values(12, 0.0)), {3, 1}); });
    CHECK_EQ(n, 3);
}

TEST(slice_with_a_step_keeps_every_qualifying_position) {
    const Tensor v = counting({7});
    expect_tensor(slice(v, 0, 0, 7, 2), {4}, {0, 2, 4, 6});
    expect_tensor(slice(v, 0, 1, 6, 3), {2}, {1, 4});
    expect_tensor(slice(v, 0, 2, 100, 4), {2}, {2, 6});
    expect_tensor(slice(v, 0, 5, 7, 5), {1}, {5});
    expect_tensor(slice(v, 0, 0, 7, 100), {1}, {0});
    expect_tensor(slice(v, 0, 3, 3, 1), {0}, {});
    expect_tensor(slice(v, 0, 9, 12, 1), {0}, {});
    expect_tensor(slice(v, 0, 4, 2, 1), {0}, {});
    const Tensor m = counting({3, 5});
    expect_tensor(slice(m, 1, 1, 5, 2), {3, 2}, {1, 3, 6, 8, 11, 13});
    expect_tensor(slice(m, 0, 0, 3, 2), {2, 5}, {0, 1, 2, 3, 4, 10, 11, 12, 13, 14});
}

TEST(slices_of_views_compose) {
    const Tensor v = counting({10});
    const Tensor tail = slice(v, 0, 3, 10, 1);
    expect_tensor(slice(tail, 0, 2, 7, 2), {3}, {5, 7, 9});
    const Tensor m = counting({4, 5});
    const Tensor inner = slice(slice(m, 0, 1, 4, 1), 1, 2, 5, 1);
    expect_tensor(inner, {3, 3}, {7, 8, 9, 12, 13, 14, 17, 18, 19});
    expect_tensor(slice(inner, 0, 1, 3, 1), {2, 3}, {12, 13, 14, 17, 18, 19});
    expect_tensor(slice(transpose(inner, 0, 1), 0, 1, 3, 1), {2, 3}, {8, 13, 18, 9, 14, 19});
    expect_tensor(transpose(slice(slice(m, 1, 1, 5, 2), 0, 2, 4, 1), 0, 1), {2, 2}, {11, 16, 13, 18});
    CHECK_NEAR(at(slice(slice(v, 0, 1, 10, 3), 0, 1, 3, 1), {1}), 7.0, 0.0);
}

TEST(views_share_their_buffer) {
    const Tensor m = counting({3, 4});
    const Tensor t = transpose(m, 0, 1);
    const Tensor s = slice(t, 0, 1, 4, 2);
    CHECK(s.data == m.data);
    (*m.data)[m.offset + 2 * 4 + 3] = -1.0;
    CHECK_NEAR(at(t, {3, 2}), -1.0, 0.0);
    CHECK_NEAR(at(s, {1, 2}), -1.0, 0.0);
    const Tensor r = add(m, m);
    CHECK(r.data != m.data);
    CHECK_EQ(r.offset, std::size_t(0));
    CHECK(r.strides == contiguous_strides(r.shape));
    const Tensor c = sum(s, {}, false);
    CHECK(c.data != m.data);
    expect_tensor(c, {2, 3}, {1, 5, 9, 3, 7, -1});
}

TEST(sum_reads_views_in_index_order) {
    const Tensor m = counting({2, 3});
    expect_tensor(sum(transpose(m, 0, 1), {0}, false), {2}, {3, 12});
    expect_tensor(sum(transpose(m, 0, 1), {1}, false), {3}, {3, 5, 7});
    const Tensor big = counting({4, 5});
    expect_tensor(sum(slice(big, 0, 2, 4, 1), {1}, false), {2}, {60, 85});
    expect_tensor(sum(slice(big, 1, 0, 5, 2), {0}, true), {1, 3}, {30, 38, 46});
    expect_tensor(add(transpose(m, 0, 1), make_tensor({2}, {100, 200})), {3, 2}, {100, 203, 101, 204, 102, 205});
}

TEST(sum_over_several_axes) {
    const Tensor c = counting({2, 3, 4});
    expect_tensor(sum(c, {0, 2}, false), {3}, {60, 92, 124});
    expect_tensor(sum(c, {2, 0}, false), {3}, {60, 92, 124});
    expect_tensor(sum(c, {2, 0}, true), {1, 3, 1}, {60, 92, 124});
    expect_tensor(sum(c, {1}, false), {2, 4}, {12, 15, 18, 21, 48, 51, 54, 57});
    expect_tensor(sum(c, {0, 1, 2}, false), {}, {276});
    expect_tensor(sum(c, {1, 2}, true), {2, 1, 1}, {66, 210});
    expect_tensor(sum(make_tensor({0, 3}, {}), {0}, false), {3}, {0, 0, 0});
}

TEST(unbroadcast_sums_stretched_axes) {
    const Tensor g = counting({2, 3, 4});
    expect_tensor(unbroadcast(g, {3, 1}), {3, 1}, {60, 92, 124});
    expect_tensor(unbroadcast(g, {1, 4}), {1, 4}, {60, 66, 72, 78});
    expect_tensor(unbroadcast(g, {2, 1, 4}), {2, 1, 4}, {12, 15, 18, 21, 48, 51, 54, 57});
    expect_tensor(unbroadcast(g, {4}), {4}, {60, 66, 72, 78});
    expect_tensor(unbroadcast(g, {1, 1, 1}), {1, 1, 1}, {276});
    expect_tensor(unbroadcast(g, {}), {}, {276});
    expect_tensor(unbroadcast(g, {2, 3, 4}), {2, 3, 4}, to_vector(g));
    const Tensor u = unbroadcast(transpose(counting({2, 3}), 0, 1), {3, 1});
    expect_tensor(u, {3, 1}, {3, 5, 7});
    CHECK(u.strides == contiguous_strides(u.shape));
    int n = 0;
    n += throws<std::invalid_argument>([&] { unbroadcast(g, {2}); });
    n += throws<std::invalid_argument>([&] { unbroadcast(g, {5, 2, 3, 4}); });
    CHECK_EQ(n, 2);
}

TEST(binary_gradients_match_finite_differences) {
    Tensor a = scrambled({3, 1}, 1);
    Tensor b = scrambled({2, 1, 4}, 2);
    const Tensor w = scrambled({2, 3, 4}, 3);
    const PairGrad pm = mul_backward(a, b, w);
    CHECK(pm.da.shape == a.shape);
    CHECK(pm.db.shape == b.shape);
    const Values want_a = numeric_grad(a, [&] { return dot(w, mul(a, b)); });
    const Values want_b = numeric_grad(b, [&] { return dot(w, mul(a, b)); });
    expect_tensor(pm.da, a.shape, want_a, 1e-8);
    expect_tensor(pm.db, b.shape, want_b, 1e-8);
    const PairGrad pa = add_backward(a, b, w);
    expect_tensor(pa.da, a.shape, numeric_grad(a, [&] { return dot(w, add(a, b)); }), 1e-8);
    expect_tensor(pa.db, b.shape, numeric_grad(b, [&] { return dot(w, add(a, b)); }), 1e-8);
    int n = 0;
    n += throws<std::invalid_argument>([&] { mul_backward(a, b, scrambled({3, 4}, 1)); });
    n += throws<std::invalid_argument>([&] { add_backward(a, a, w); });
    CHECK_EQ(n, 2);
}

TEST(sum_backward_puts_reduced_axes_back) {
    expect_tensor(sum_backward(make_tensor({2}, {5, 7}), {2, 3}, {1}, false), {2, 3}, {5, 5, 5, 7, 7, 7});
    expect_tensor(sum_backward(make_tensor({3}, {1, 2, 3}), {3, 3}, {1}, false), {3, 3}, {1, 1, 1, 2, 2, 2, 3, 3, 3});
    expect_tensor(sum_backward(make_tensor({3}, {1, 2, 3}), {3, 3}, {0}, false), {3, 3}, {1, 2, 3, 1, 2, 3, 1, 2, 3});
    expect_tensor(sum_backward(make_tensor({2, 2}, {1, 2, 3, 4}), {2, 3, 2}, {1}, false), {2, 3, 2},
                  {1, 2, 1, 2, 1, 2, 3, 4, 3, 4, 3, 4});
    expect_tensor(sum_backward(make_tensor({3}, {1, 2, 3}), {2, 3, 2}, {2, 0}, false), {2, 3, 2},
                  {1, 1, 2, 2, 3, 3, 1, 1, 2, 2, 3, 3});
    expect_tensor(sum_backward(make_tensor({}, {4}), {2, 2}, {0, 1}, false), {2, 2}, {4, 4, 4, 4});
    int n = 0;
    n += throws<std::invalid_argument>([] { sum_backward(make_tensor({3}, {1, 2, 3}), {2, 3}, {1}, false); });
    n += throws<std::invalid_argument>([] { sum_backward(make_tensor({2}, {1, 2}), {2, 3}, {1}, true); });
    CHECK_EQ(n, 2);
}

TEST(chained_gradient_through_views) {
    // L = dot(w, sum(mul(transpose(a), b) + c, axis 1)), with a stored 4 x 3.
    Tensor a = scrambled({4, 3}, 5);
    Tensor b = scrambled({3, 1}, 6);
    Tensor c = scrambled({4}, 7);
    const Tensor w = scrambled({3}, 8);
    auto loss = [&] { return dot(w, sum(add(mul(transpose(a, 0, 1), b), c), {1}, false)); };
    const Tensor at_view = transpose(a, 0, 1);
    const Tensor prod = mul(at_view, b);
    const Tensor g_sum = sum_backward(w, {3, 4}, {1}, false);
    const PairGrad g_add = add_backward(prod, c, g_sum);
    const PairGrad g_mul = mul_backward(at_view, b, g_add.da);
    // g_mul.da is the gradient for the transposed view; transpose it back.
    expect_tensor(transpose(g_mul.da, 0, 1), {4, 3}, numeric_grad(a, loss), 1e-8);
    expect_tensor(g_mul.db, {3, 1}, numeric_grad(b, loss), 1e-8);
    expect_tensor(g_add.db, {4}, numeric_grad(c, loss), 1e-8);
}

TEST_MAIN

