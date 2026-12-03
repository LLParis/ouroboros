#include "bytes.hpp"

long end_with_only_bytes() { return end_of(Extent{KIB(1), 24}); }

long round_with_only_bytes(long n) { return ROUND_UP(n, KIB(1)); }
