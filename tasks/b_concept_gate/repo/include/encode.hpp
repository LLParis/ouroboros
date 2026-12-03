#pragma once
#include <concepts>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>

// encode(value) renders a value as text:
//   bool              "true" or "false"
//   signed integer    "i" and the digits, as in "i-5"
//   unsigned integer  "u" and the digits, as in "u5"
//   floating point    "f" and two decimals, as in "f1.50"
//   string-like       "s:" and the text, for anything convertible to std::string_view
//   to_text() object  "t:" and the text, for a const member to_text() returning anything
//                     convertible to std::string
//   any other range   "[", the encoded elements joined by ",", then "]". This covers
//                     containers, C arrays, nested ranges and views, including views that
//                     can only be iterated when not const. Elements follow these same rules.
// Arguments may be lvalues or rvalues, const or not.

std::string fixed2(double value);

template <typename T>
concept Integer = std::is_integral_v<T> && !std::is_same_v<T, bool>;

template <typename T>
concept SignedInteger = std::is_integral_v<T> && std::is_signed_v<T> && !std::is_same_v<T, bool>;

template <typename T>
concept Textual = requires(const T& value) {
    { value.to_text() } -> std::same_as<std::string>;
};

template <typename T>
concept StringLike = std::convertible_to<const T&, std::string_view>;

template <typename R>
concept Sequence = std::ranges::range<R> && !StringLike<R>;

inline std::string encode(bool value) { return value ? "true" : "false"; }

template <Integer T>
std::string encode(T value) {
    return "u" + std::to_string(value);
}

template <SignedInteger T>
std::string encode(T value) {
    return "i" + std::to_string(value);
}

template <Sequence R>
std::string encode(const R& range) {
    std::string out = "[";
    bool first = true;
    for (const typename R::value_type& item : range) {
        if (!first) out += ",";
        first = false;
        out += encode(item);
    }
    return out + "]";
}

template <std::floating_point T>
std::string encode(T value) {
    return "f" + fixed2(value);
}

template <StringLike T>
std::string encode(const T& value) {
    return "s:" + std::string(std::string_view(value));
}

template <Textual T>
std::string encode(const T& value) {
    return "t:" + std::string(value.to_text());
}
