#include "chunk_size.hpp"

int hex_digit(char c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool push_hex_digit(std::uint64_t& value, int digit, std::uint64_t limit) noexcept {
    std::uint64_t d = static_cast<std::uint64_t>(digit);
    if (d > limit) return false;
    if (value > (limit - d) / 16) return false;
    value = value * 16 + d;
    return true;
}

