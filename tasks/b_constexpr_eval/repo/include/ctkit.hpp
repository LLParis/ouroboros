#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace ct {

inline constexpr std::size_t npos = static_cast<std::size_t>(-1);

// Rotates x left by n bits, for n from 0 to 31.
constexpr std::uint32_t rotl32(std::uint32_t x, unsigned n) {
    return (x << n) | (x >> (32 - n));
}

// One mixing step of the 16-bit lane: (lane ^ byte) * 40503, modulo 65536.
constexpr std::uint16_t mix16(std::uint16_t lane, std::uint8_t byte) {
    return static_cast<std::uint16_t>((lane ^ byte) * 40503);
}

// The four bytes at p, read as an unsigned little-endian value.
constexpr std::uint32_t load32(const char* p) {
    if (std::is_constant_evaluated()) {
        return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8 |
               static_cast<std::uint32_t>(p[2]) << 16 | static_cast<std::uint32_t>(p[3]) << 24;
    }
    std::uint32_t value;
    std::memcpy(&value, p, sizeof value);
    return value;
}

// Digest of any bytes, with the same value at compile time and at run time.
constexpr std::uint32_t digest(std::string_view text) {
    std::uint32_t h = 0x811C9DC5u;
    std::uint16_t lane = 0x1D0F;
    std::size_t i = 0;
    for (; i + 4 <= text.size(); i += 4) {
        h = rotl32(h ^ load32(text.data() + i), static_cast<unsigned>(i % 32)) * 16777619u;
        lane = mix16(lane, static_cast<std::uint8_t>(h));
    }
    for (; i < text.size(); ++i) {
        lane = mix16(lane, static_cast<std::uint8_t>(text[i]));
    }
    return h ^ (static_cast<std::uint32_t>(lane) << 16);
}

// Position of the last c in text, or npos if c does not occur.
constexpr std::size_t rfind_char(std::string_view text, char c) {
    const char* begin = text.data();
    for (const char* p = begin + text.size() - 1; p >= begin; --p) {
        if (*p == c) {
            return static_cast<std::size_t>(p - begin);
        }
    }
    return npos;
}

// The part of path after its last '/', or all of path if it has none.
constexpr std::string_view base_name(std::string_view path) {
    const std::size_t slash = rfind_char(path, '/');
    return slash == npos ? path : path.substr(slash + 1);
}

// Digest of the base name of path.
constexpr std::uint32_t file_id(std::string_view path) { return digest(base_name(path)); }

}  // namespace ct
