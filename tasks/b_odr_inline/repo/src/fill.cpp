#include "dial.hpp"

// num / den as a whole number.
inline int ratio(int num, int den) { return num / den; }

int percent_full(int used, int capacity) { return ratio(used * 100, capacity); }
