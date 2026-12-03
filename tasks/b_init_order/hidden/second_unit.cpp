#include "units.hpp"

int ticket_from_second() { return next_ticket(); }
bool missing_alias_from_second() { return find_alias("nope") == &kNoAlias; }
int calls_seen_by_second() { return convert_calls; }
double convert_from_second(double value) { return convert(value, "min", "s"); }
