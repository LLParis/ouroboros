#include "add.hpp"
#include "mini_test.hpp"
TEST(adds_negative) { CHECK_EQ(add(-2, -3), -5); }
TEST(adds_mixed) { CHECK_EQ(add(-2, 3), 1); }
TEST_MAIN
