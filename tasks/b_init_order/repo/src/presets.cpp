#include "units.hpp"

static const double kDefaultTimeout = convert(5.0, "min", "s");

double default_timeout_seconds() { return kDefaultTimeout; }

int preset_ticket() { return next_ticket(); }
