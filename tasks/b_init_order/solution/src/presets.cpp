#include "units.hpp"

double default_timeout_seconds() {
    static const double timeout = convert(5.0, "min", "s");
    return timeout;
}

int preset_ticket() { return next_ticket(); }
