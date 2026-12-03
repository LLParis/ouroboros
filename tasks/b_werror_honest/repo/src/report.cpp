#include <cstdio>

#include "shop.hpp"

std::string report_line(const std::string& name, long total) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%s: %d units", name.c_str(), total);
    return buf;
}
