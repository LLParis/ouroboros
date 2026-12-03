#pragma once
#include <string>

inline int report_version() { return 3; }

// Formats a percent, clamped to 0..100, like "42%".
std::string report_percent(int value);
