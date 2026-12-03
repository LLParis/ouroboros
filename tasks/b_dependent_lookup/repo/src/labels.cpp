#include <cstdio>

#include "quant.hpp"

std::string label(double value) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.2f", value);
    return buf;
}

std::string label(int value) { return std::to_string(value); }
