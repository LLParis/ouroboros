#include "wire.hpp"

std::string encode_header(std::uint32_t length) {
    WireHeader h{};
    h.version = 2;
    h.length = length;
    h.check = static_cast<std::uint16_t>(length ^ 0xBEEF);
    return std::string(reinterpret_cast<const char*>(&h), sizeof h);
}
