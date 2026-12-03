#include "varint.hpp"

std::size_t uvarint_size(std::uint64_t v) {
    std::size_t n = 1;
    while (v >= 0x80) {
        v >>= 7;
        ++n;
    }
    return n;
}

void put_uvarint(std::vector<std::uint8_t>& out, std::uint64_t v) {
    while (v >= 0x80) {
        out.push_back(static_cast<std::uint8_t>(v | 0x80));
        v >>= 7;
    }
    out.push_back(static_cast<std::uint8_t>(v));
}

void put_svarint(std::vector<std::uint8_t>& out, std::int64_t v) {
    std::uint64_t u = static_cast<std::uint64_t>(v);
    put_uvarint(out, (u << 1) ^ (v < 0 ? ~std::uint64_t(0) : std::uint64_t(0)));
}

std::optional<std::uint64_t> VarintReader::read_u() {
    auto fail = [this](VarintError why) {
        error_ = why;
        return std::optional<std::uint64_t>();
    };
    std::uint64_t value = 0;
    std::size_t at = pos_;
    for (unsigned i = 0; i < 10; ++i, ++at) {
        if (at == size_) return fail(VarintError::Truncated);
        std::uint8_t b = data_[at];
        if (b & 0x80) {
            value |= static_cast<std::uint64_t>(b & 0x7F) << (7 * i);
            continue;
        }
        if (i == 9 && b > 1) return fail(VarintError::Overflow);
        if (b == 0 && i > 0) return fail(VarintError::Overlong);
        value |= static_cast<std::uint64_t>(b) << (7 * i);
        pos_ = at + 1;
        error_ = VarintError::None;
        return value;
    }
    return fail(VarintError::Overflow);
}

std::optional<std::int64_t> VarintReader::read_s() {
    std::optional<std::uint64_t> u = read_u();
    if (!u) return std::nullopt;
    return static_cast<std::int64_t>((*u >> 1) ^ (~(*u & 1) + 1));
}

bool VarintReader::skip(std::size_t count) {
    for (; count > 0; --count) {
        if (!read_u()) return false;
    }
    return true;
}

