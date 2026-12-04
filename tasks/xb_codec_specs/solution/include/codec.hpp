#pragma once
#include <charconv>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <system_error>
#include <type_traits>

// wire::Codec<T>: the text form of values of type T.
//
//     static std::string encode(const T& value);
//     static bool decode(const std::string& text, T& out);
//     static constexpr const char* kind;
//
// Contract of every Codec, whatever T is:
//
//   * decode(encode(v), out) returns true and leaves out equal to v, for every value v.
//   * decode accepts a text only when the whole text, from its first to its last
//     character, is the form of one value. When it refuses, it returns false and `out`
//     is untouched.
//   * The text encode returns never contains a line break.
//   * kind is a compile-time constant naming the form; a program has one Codec per type,
//     and every translation unit sees the same one.
//
// Which header gives which types their Codec:
//
//   * codec.hpp alone is enough for every arithmetic type other than bool (kind
//     "number"), for bool, for std::string and for std::vector<T> of any T that has a
//     Codec. text_codec.hpp states the forms of the last three.
//   * A type of the application gets its Codec from the header named after it, such as
//     geometry_codec.hpp.
//   * Each of these headers compiles as the first or only include of a translation unit,
//     and any number of translation units of one program may include any of them.
//   * Using Codec<T> for a type that has no Codec does not compile.
//
// The form "number":
//
//   * Integer types, the character types among them, are written as their value in
//     decimal digits, with a leading '-' when negative: (char)65 is "65".
//   * Floating-point types are written so that every finite value comes back exactly.
//   * decode refuses a text with spaces, with a '+' sign or with anything after the
//     number, and refuses a number that T cannot hold.

namespace wire {

template <class T>
struct Codec {
    static_assert(std::is_arithmetic_v<T>, "wire::Codec has no form for this type");

    static constexpr const char* kind = "number";
    static std::string encode(const T& value);
    static bool decode(const std::string& text, T& out);
};

template <class T>
std::string Codec<T>::encode(const T& value) {
    std::ostringstream os;
    if constexpr (std::is_floating_point_v<T>) {
        os << std::setprecision(std::numeric_limits<T>::max_digits10) << value;
    } else if constexpr (std::is_signed_v<T>) {
        os << static_cast<long long>(value);
    } else {
        os << static_cast<unsigned long long>(value);
    }
    return os.str();
}

template <class T>
bool Codec<T>::decode(const std::string& text, T& out) {
    T value{};
    const char* const last = text.data() + text.size();
    const std::from_chars_result result = std::from_chars(text.data(), last, value);
    if (result.ec != std::errc() || result.ptr != last) return false;
    out = value;
    return true;
}

// Short forms of Codec<T>::encode and Codec<T>::decode.
template <class T>
std::string to_wire(const T& value) {
    return Codec<T>::encode(value);
}

template <class T>
bool from_wire(const std::string& text, T& out) {
    return Codec<T>::decode(text, out);
}

}  // namespace wire

#include "text_codec.hpp"
