#include <cmath>
#include <numeric>
#include <type_traits>
#include <vector>

#include "fixed.hpp"
#include "mini_test.hpp"

static double add_one(double d) { return d + 1.0; }

TEST(mixed_with_double) {
    const Fixed a = 1.25;
    CHECK_EQ((a + 0.5).raw(), 1750000);
    CHECK_EQ((0.5 + a).raw(), 1750000);
    CHECK_EQ((a - 0.25).raw(), 1000000);
    CHECK_EQ((a * 2.0).raw(), 2500000);
    CHECK_EQ((5.0 / a).raw(), 4000000);
}

TEST(mixed_with_int) {
    const Fixed a = 1.5;
    CHECK_EQ((a + 1).raw(), 2500000);
    CHECK_EQ((1 + a).raw(), 2500000);
    CHECK_EQ((3 - a).raw(), 1500000);
    CHECK_EQ((a * 3).raw(), 4500000);
    CHECK_EQ((a / 2).raw(), 750000);
}

TEST(mixed_with_other_integers) {
    const Fixed a = 1.5;
    CHECK_EQ((a + 2L).raw(), 3500000);
    CHECK_EQ((2u * a).raw(), 3000000);
    CHECK_EQ((a - 1ULL).raw(), 500000);
    const Fixed from_long = 5L;
    const Fixed from_unsigned = 5u;
    CHECK(from_long == from_unsigned);
}

TEST(results_are_fixed) {
    const Fixed a = 1.0;
    static_assert(std::is_same_v<decltype(a + 1), Fixed>);
    static_assert(std::is_same_v<decltype(2.0 * a), Fixed>);
    static_assert(std::is_same_v<decltype(-a), Fixed>);
    CHECK_EQ((-a).raw(), -1000000);
}

TEST(mixed_comparisons) {
    const Fixed a = 1.25;
    CHECK(a == 1.25);
    CHECK(1.25 == a);
    CHECK(a != 2);
    CHECK(a < 2);
    CHECK(2 > a);
    CHECK(a <= 1.25);
    CHECK(a >= 1L);
}

TEST(large_integers_stay_exact) {
    const Fixed big = Fixed::from_raw(0) + 9000000000001LL;
    CHECK_EQ(big.raw(), 9000000000001000000LL);
    CHECK(big == 9000000000001LL);
    CHECK(big != 9000000000000LL);
    const Fixed direct = 9000000000001LL;
    CHECK_EQ(direct.raw(), 9000000000001000000LL);
}

TEST(unary_minus_stays_exact) {
    const Fixed f = Fixed::from_raw(9007199254740993LL);
    CHECK_EQ((-f).raw(), -9007199254740993LL);
}

TEST(implicit_conversions_stay) {
    const Fixed f = 2.5;
    const double d = f;
    CHECK_EQ(d, 2.5);
    CHECK_EQ(add_one(f), 3.5);
    CHECK_NEAR(std::sqrt(Fixed(4.0)), 2.0, 1e-9);
    const std::vector<Fixed> v{1.5, 2.5};
    CHECK_EQ(std::accumulate(v.begin(), v.end(), Fixed{}).raw(), 4000000);
}

TEST_MAIN
