#pragma once
#include <cmath>
#include <compare>
#include <concepts>
#include <cstdint>
#include <type_traits>

template <typename T>
concept BuiltinNumber = std::is_arithmetic_v<T>;

// Decimal fixed point: a signed 64-bit count of millionths.
//
// A Fixed can be initialized from any built-in arithmetic type and can be passed to
// anything that takes a double.
//
// + - * / and all comparisons work between two Fixed values and between a Fixed and any
// built-in arithmetic type, on either side. The mixed forms first convert the built-in
// operand to Fixed: integers exactly, floating point rounded to the nearest millionth.
// They then work in Fixed, so arithmetic results are Fixed and never pass through a
// double. Unary minus gives an exact Fixed too. Products and quotients round to the
// nearest millionth, with ties away from zero.
class Fixed {
public:
    constexpr Fixed() = default;
    template <std::integral I>
    Fixed(I value) : raw_(static_cast<std::int64_t>(value) * kScale) {}
    template <std::floating_point F>
    Fixed(F value) : raw_(std::llround(static_cast<double>(value) * static_cast<double>(kScale))) {}

    static constexpr Fixed from_raw(std::int64_t raw) {
        Fixed f;
        f.raw_ = raw;
        return f;
    }
    constexpr std::int64_t raw() const { return raw_; }

    operator double() const { return static_cast<double>(raw_) / static_cast<double>(kScale); }

    Fixed operator-() const { return from_raw(-raw_); }

    friend Fixed operator+(Fixed a, Fixed b) { return from_raw(a.raw_ + b.raw_); }
    friend Fixed operator-(Fixed a, Fixed b) { return from_raw(a.raw_ - b.raw_); }
    friend Fixed operator*(Fixed a, Fixed b);
    friend Fixed operator/(Fixed a, Fixed b);
    friend bool operator==(Fixed a, Fixed b) { return a.raw_ == b.raw_; }
    friend std::strong_ordering operator<=>(Fixed a, Fixed b) { return a.raw_ <=> b.raw_; }

    template <BuiltinNumber N> friend Fixed operator+(Fixed a, N b) { return a + Fixed(b); }
    template <BuiltinNumber N> friend Fixed operator+(N a, Fixed b) { return Fixed(a) + b; }
    template <BuiltinNumber N> friend Fixed operator-(Fixed a, N b) { return a - Fixed(b); }
    template <BuiltinNumber N> friend Fixed operator-(N a, Fixed b) { return Fixed(a) - b; }
    template <BuiltinNumber N> friend Fixed operator*(Fixed a, N b) { return a * Fixed(b); }
    template <BuiltinNumber N> friend Fixed operator*(N a, Fixed b) { return Fixed(a) * b; }
    template <BuiltinNumber N> friend Fixed operator/(Fixed a, N b) { return a / Fixed(b); }
    template <BuiltinNumber N> friend Fixed operator/(N a, Fixed b) { return Fixed(a) / b; }
    template <BuiltinNumber N> friend bool operator==(Fixed a, N b) { return a == Fixed(b); }
    template <BuiltinNumber N> friend std::strong_ordering operator<=>(Fixed a, N b) { return a <=> Fixed(b); }

private:
    static constexpr std::int64_t kScale = 1000000;
    std::int64_t raw_ = 0;
};
