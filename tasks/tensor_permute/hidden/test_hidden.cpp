#include <random>
#include <stdexcept>

#include "mini_test.hpp"
#include "tensor.hpp"

static Tensor random_tensor(std::vector<std::size_t> shape, unsigned seed) {
    Tensor t(shape);
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> dist(-1.0, 1.0);
    std::vector<std::size_t> index(shape.size(), 0);
    while (true) {
        t.at(index) = dist(gen);
        std::size_t i = shape.size();
        while (i-- > 0) {
            if (++index[i] < shape[i]) break;
            index[i] = 0;
            if (i == 0) return t;
        }
    }
}

TEST(permute_rank4_every_element) {
    Tensor m = random_tensor({2, 3, 4, 5}, 1);
    Tensor t = m.permute({3, 1, 0, 2});
    for (std::size_t a = 0; a < 2; ++a)
        for (std::size_t b = 0; b < 3; ++b)
            for (std::size_t c = 0; c < 4; ++c)
                for (std::size_t d = 0; d < 5; ++d) CHECK_EQ(t.at({d, b, a, c}), m.at({a, b, c, d}));
}

TEST(permute_then_inverse) {
    Tensor m = random_tensor({3, 2, 4}, 2);
    Tensor back = m.permute({1, 2, 0}).permute({2, 0, 1});
    for (std::size_t a = 0; a < 3; ++a)
        for (std::size_t b = 0; b < 2; ++b)
            for (std::size_t c = 0; c < 4; ++c) CHECK_EQ(back.at({a, b, c}), m.at({a, b, c}));
}

TEST(permute_rejects_repeat) {
    Tensor m = random_tensor({2, 2, 2}, 3);
    bool threw = false;
    try {
        m.permute({0, 0, 1});
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(at_rejects_coordinate_past_axis) {
    Tensor m = random_tensor({2, 3}, 4);
    bool threw = false;
    try {
        m.at({0, 4});
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(contract_rank3_rank3_middle_axes) {
    Tensor a = random_tensor({2, 3, 2}, 5);
    Tensor b = random_tensor({4, 3, 2}, 6);
    Tensor r = a.contract(b, 1, 1);
    CHECK_EQ(r.rank(), std::size_t(4));
    double expect = 0.0;
    for (std::size_t s = 0; s < 3; ++s) expect += a.at({1, s, 0}) * b.at({3, s, 1});
    CHECK_NEAR(r.at({1, 0, 3, 1}), expect, 1e-12);
}

TEST(contract_to_scalar) {
    Tensor a = random_tensor({5}, 7);
    Tensor b = random_tensor({5}, 8);
    Tensor r = a.contract(b, 0, 0);
    CHECK_EQ(r.rank(), std::size_t(0));
    double expect = 0.0;
    for (std::size_t s = 0; s < 5; ++s) expect += a.at({s}) * b.at({s});
    CHECK_NEAR(r.at({}), expect, 1e-12);
}

TEST(contract_mismatch_throws) {
    Tensor a = random_tensor({2, 3}, 9);
    Tensor b = random_tensor({2, 2}, 10);
    bool threw = false;
    try {
        a.contract(b, 1, 0);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

TEST_MAIN
