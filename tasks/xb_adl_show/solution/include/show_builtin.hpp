#pragma once
#include <concepts>
#include <string>
#include <type_traits>

// show::append(out, value) adds the text of `value` to the end of `out`. This header
// covers the built-in types and text:
//
//   bool                  "true" or "false"
//   char                  the character itself
//   every other built-in  the value in decimal digits, with a leading '-' when negative.
//   integer type          signed char and unsigned char count as integer types here,
//                         and so do short, long, long long and every unsigned type.
//   float, double         what printf prints for "%g": 2.5, 0.333333, 1e+06
//   std::string           its characters
//   const char*           its characters, whether the argument is a pointer or a string
//                         literal; a null pointer gives "(null)"
//
// A call with an argument of any of these types compiles and picks the row of that type.

namespace show {

void append(std::string& out, bool value);
void append(std::string& out, char value);
void append(std::string& out, const char* value);
void append(std::string& out, const std::string& value);
void append(std::string& out, double value);

namespace detail {
void append_signed(std::string& out, long long value);
void append_unsigned(std::string& out, unsigned long long value);
}  // namespace detail

template <std::integral T>
void append(std::string& out, T value) {
    if constexpr (std::is_signed_v<T>) {
        detail::append_signed(out, value);
    } else {
        detail::append_unsigned(out, value);
    }
}

}  // namespace show
