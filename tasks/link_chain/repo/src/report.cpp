#include "report.hpp"

#include "cmath_util.h"

std::string report_percent(int value) { return std::to_string(clamp_int(value, 0, 100)) + "%"; }
