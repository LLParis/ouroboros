#include <cstdio>

#include "codec.hpp"

std::string hex_upper(const std::string& text) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%08X", checksum(text));
    return buf;
}
