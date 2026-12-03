#pragma once
#include <cstdint>
#include <string>

// Exact wire formats, with no padding: WireHeader is 7 bytes and WireTrailer is 6 bytes.
#pragma pack(push, 1)
struct WireHeader {
    std::uint8_t version;
    std::uint32_t length;
    std::uint16_t check;
};

#ifdef WIRE_EXTENDED
struct WireTrailer {
    std::uint32_t crc;
    std::uint16_t magic;
};
#pragma pack(pop)
#endif

// The 7 header bytes for a payload of this length: version 2, then the length, then
// length ^ 0xBEEF in the low 16 bits as the check field.
std::string encode_header(std::uint32_t length);
