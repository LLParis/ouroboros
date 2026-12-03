#include <cstdint>
#include <type_traits>

#include "fixed.hpp"
#include "mini_test.hpp"

TEST(short_and_byte_operands) {
    const Fixed a = 2.5;
    CHECK_EQ((a * static_cast<short>(2)).raw(), 5000000);
    CHECK_EQ((static_cast<std::uint8_t>(3) + a).raw(), 5500000);
    CHECK(a > static_cast<short>(2));
    const Fixed s = static_cast<short>(7);
    CHECK_EQ(s.raw(), 7000000);
}

TEST(float_and_long_double_operands) {
    const Fixed a = 1.5;
    CHECK_EQ((a + 0.25f).raw(), 1750000);
    CHECK_EQ((0.5L * a).raw(), 750000);
    CHECK(a == 1.5f);
    CHECK(1.75L > a);
    const Fixed f = 0.5f;
    CHECK_EQ(f.raw(), 500000);
}

TEST(result_types_for_every_operand) {
    const Fixed a = 1.0;
    static_assert(std::is_same_v<decltype(a - 1L), Fixed>);
    static_assert(std::is_same_v<decltype(1u + a), Fixed>);
    static_assert(std::is_same_v<decltype(a / 2.0f), Fixed>);
    static_assert(std::is_same_v<decltype(3ULL * a), Fixed>);
    CHECK_EQ((a / 2.0f).raw(), 500000);
}

TEST(integers_never_pass_through_double) {
    const Fixed huge = 9000000000001LL;
    CHECK_EQ((huge - 1).raw(), 9000000000000000000LL);
    CHECK_EQ((huge * 1).raw(), 9000000000001000000LL);
    CHECK_EQ((huge / 1L).raw(), 9000000000001000000LL);
    CHECK(huge > 9000000000000LL);
    CHECK(9000000000002LL > huge);
}

TEST(two_fixed_values_stay_exact) {
    const Fixed a = Fixed::from_raw(9007199254740993LL);
    const Fixed b = Fixed::from_raw(2);
    CHECK_EQ((a + b).raw(), 9007199254740995LL);
    CHECK_EQ((a - b).raw(), 9007199254740991LL);
    CHECK(a > Fixed::from_raw(9007199254740992LL));
    CHECK(a != Fixed::from_raw(9007199254740992LL));
}

TEST(rounding_to_nearest_millionth) {
    const Fixed third = Fixed(1) / 3;
    CHECK_EQ(third.raw(), 333333);
    CHECK_EQ((Fixed(2) / 3).raw(), 666667);
    CHECK_EQ((Fixed(-2) / 3).raw(), -666667);
    CHECK_EQ((Fixed::from_raw(1) * 0.5).raw(), 1);
    CHECK_EQ((Fixed(0.1234567) + 0).raw(), 123457);
}

TEST(minus_on_mixed_results) {
    const Fixed a = 1.5;
    CHECK_EQ((-(a + 1)).raw(), -2500000);
    const Fixed z;
    CHECK_EQ((-z).raw(), 0);
    CHECK(-a < 0);
    CHECK(0 > -a);
}

TEST_MAIN
