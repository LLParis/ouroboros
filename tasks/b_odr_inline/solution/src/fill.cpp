#include "dial.hpp"

namespace {
// num / den, dropping the fraction.
int whole_ratio(int num, int den) { return num / den; }
}  // namespace

int percent_full(int used, int capacity) { return whole_ratio(used * 100, capacity); }
