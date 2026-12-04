#include "pack/buffer.hpp"

namespace pack {

void Writer::put_varint(std::uint64_t value) {
    while (value >= 0x80) {
        put_byte(static_cast<std::uint8_t>(value) | 0x80);
        value >>= 7;
    }
    put_byte(static_cast<std::uint8_t>(value));
}

void Writer::put_fixed32(std::uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) put_byte(static_cast<std::uint8_t>(value >> shift));
}

void Writer::put_bytes(const std::uint8_t* data, std::size_t size) { bytes_.insert(bytes_.end(), data, data + size); }

std::uint8_t Reader::get_byte() {
    if (pos_ >= size_) throw Truncated("the input ended inside a value");
    return data_[pos_++];
}

std::uint64_t Reader::get_varint() {
    std::uint64_t value = 0;
    for (int group = 0; group < 5; ++group) {
        const std::uint8_t byte = get_byte();
        value |= static_cast<std::uint64_t>(byte & 0x7f) << (7 * group);
        if ((byte & 0x80) == 0) return value;
    }
    throw Malformed("a number runs on for too many bytes");
}

std::uint32_t Reader::get_fixed32() {
    std::uint32_t value = 0;
    for (int shift = 0; shift <= 24; shift += 8) value |= static_cast<std::uint32_t>(get_byte()) << shift;
    return value;
}

const std::uint8_t* Reader::get_bytes(std::size_t size) {
    const std::uint8_t* bytes = data_ + pos_;
    pos_ += size;
    if (pos_ > size_) throw Truncated("the input ended inside a run of bytes");
    return bytes;
}

}  // namespace pack

std::uint32_t checksum(const std::uint8_t* data, std::size_t size) {
    std::uint32_t digest = 2166136261u;
    for (std::size_t i = 0; i < size; ++i) {
        digest ^= data[i];
        digest *= 16777619u;
    }
    return digest;
}
