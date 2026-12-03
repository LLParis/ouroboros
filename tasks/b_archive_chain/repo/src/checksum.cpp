#include "codec.hpp"

std::uint32_t checksum(const std::string& text) {
    std::uint32_t h = 2166136261u;
    for (unsigned char c : text) {
        h = (h ^ c) * 16777619u;
    }
    return h;
}
