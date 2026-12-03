#include "units.hpp"

static const double early_convert = convert(1.0, "km", "m");
static const double early_factor = factor_of("h");
static const double early_timeout = default_timeout_seconds();
static const bool early_alias_missing = find_alias("nope") == &kNoAlias;
static const bool early_alias_found = std::string(find_alias("hour")->unit) == "h";
static const int early_ticket = next_ticket();
static const int early_calls = convert_calls;

double early_convert_value() { return early_convert; }
double early_factor_value() { return early_factor; }
double early_timeout_value() { return early_timeout; }
bool early_alias_missing_value() { return early_alias_missing; }
bool early_alias_found_value() { return early_alias_found; }
int early_ticket_value() { return early_ticket; }
int early_calls_value() { return early_calls; }
