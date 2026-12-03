#include "budget.hpp"

long blocks_with_only_budget() { return Budget(MIB(1)).free_blocks(); }
