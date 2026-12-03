#include <cstdio>

#include "codec.hpp"

std::string hex_digest(const std::string& text) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%08x", checksum(text));
    return buf;
}

static std::string hex_encode(const std::string& text) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    for (unsigned char c : text) {
        out += digits[c >> 4];
        out += digits[c & 15];
    }
    return out;
}

static Registrar hex_registrar("hex", hex_encode);
