#include "add.hpp"
#include "mini_test.hpp"
TEST(adds_small) { CHECK_EQ(add(2, 3), 5); }
TEST(adds_zero) { CHECK_EQ(add(0, 0), 0); }
TEST_MAIN
