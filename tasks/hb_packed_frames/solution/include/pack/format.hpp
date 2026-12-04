#pragma once
#include <concepts>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include "pack/buffer.hpp"

// Format<T> writes and reads one value of type T in the byte format of
// include/pack/buffer.hpp. Other headers add formats for their own types.
//
//   C1  bool: one byte, 0 or 1. Any other byte is Malformed.
//   C2  Unsigned integer types are varints (W1); signed integer types follow
//       W2. A number that does not fit the type being read is Malformed.
//   C3  std::string: its size as a varint, then its bytes unchanged. Every
//       byte value may occur in a string.
//   C4  std::vector<T>: the number of elements as a varint, then the elements.
//   C5  std::optional<T>: one byte, 0 for empty or 1 followed by the value.
//       Any other byte is Malformed.
//   C6  A size or count that comes from the input is a claim, not a fact.
//       Every element takes at least one byte, so a claim that the rest of
//       the input cannot hold is Truncated, and it is reported without first
//       setting memory aside for the claimed number of elements.

namespace pack {

template <typename T>
struct Format;

template <>
struct Format<bool> {
    static void put(Writer& out, bool value) { out.put_byte(value ? 1 : 0); }
    static bool get(Reader& in) {
        const std::uint8_t byte = in.get_byte();
        if (byte > 1) throw Malformed("a bool is 0 or 1");
        return byte == 1;
    }
};

template <std::unsigned_integral T>
struct Format<T> {
    static void put(Writer& out, T value) { out.put_varint(value); }
    static T get(Reader& in) {
        const std::uint64_t raw = in.get_varint();
        if (raw > std::numeric_limits<T>::max()) throw Malformed("the number does not fit its type");
        return static_cast<T>(raw);
    }
};

template <std::signed_integral T>
struct Format<T> {
    static void put(Writer& out, T value) {
        const std::int64_t wide = value;
        out.put_varint((static_cast<std::uint64_t>(wide) << 1) ^ static_cast<std::uint64_t>(wide >> 63));
    }
    static T get(Reader& in) {
        const std::uint64_t raw = in.get_varint();
        const std::int64_t wide = static_cast<std::int64_t>(raw >> 1) ^ -static_cast<std::int64_t>(raw & 1);
        if (wide < std::numeric_limits<T>::min() || wide > std::numeric_limits<T>::max()) {
            throw Malformed("the number does not fit its type");
        }
        return static_cast<T>(wide);
    }
};

template <>
struct Format<std::string> {
    static void put(Writer& out, const std::string& text) {
        out.put_varint(text.size());
        out.put_bytes(reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
    }
    static std::string get(Reader& in) {
        const std::uint64_t size = in.get_varint();
        if (size > in.remaining()) throw Truncated("the input is too short for the string");
        const std::uint8_t* bytes = in.get_bytes(static_cast<std::size_t>(size));
        return std::string(bytes, bytes + size);
    }
};

template <typename T>
struct Format<std::vector<T>> {
    static void put(Writer& out, const std::vector<T>& values) {
        out.put_varint(values.size());
        for (const T& value : values) Format<T>::put(out, value);
    }
    static std::vector<T> get(Reader& in) {
        const std::uint64_t count = in.get_varint();
        if (count > in.remaining()) throw Truncated("the input is too short for the element count");
        std::vector<T> values;
        values.reserve(count);
        for (std::uint64_t i = 0; i < count; ++i) values.push_back(Format<T>::get(in));
        return values;
    }
};

template <typename T>
struct Format<std::optional<T>> {
    static void put(Writer& out, const std::optional<T>& value) {
        out.put_byte(value.has_value() ? 1 : 0);
        if (value.has_value()) Format<T>::put(out, *value);
    }
    static std::optional<T> get(Reader& in) {
        const std::uint8_t tag = in.get_byte();
        if (tag > 1) throw Malformed("an optional starts with 0 or 1");
        if (tag == 0) return std::nullopt;
        return Format<T>::get(in);
    }
};

template <typename T>
void encode(Writer& out, const T& value) {
    Format<T>::put(out, value);
}

template <typename T>
T decode(Reader& in) {
    return Format<T>::get(in);
}

template <typename T>
Bytes to_bytes(const T& value) {
    Writer out;
    encode(out, value);
    return out.bytes();
}

// The value the bytes hold. The whole input belongs to the value, so bytes
// left over after it are Malformed.
template <typename T>
T from_bytes(const Bytes& bytes) {
    Reader in(bytes);
    T value = decode<T>(in);
    if (in.remaining() != 0) throw Malformed("bytes left over after the value");
    return value;
}

}  // namespace pack
