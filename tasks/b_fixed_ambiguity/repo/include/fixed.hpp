#pragma once
#include <compare>
#include <cstdint>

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
    Fixed(int value) : raw_(value * kScale) {}
    Fixed(double value);

    static constexpr Fixed from_raw(std::int64_t raw) {
        Fixed f;
        f.raw_ = raw;
        return f;
    }
    constexpr std::int64_t raw() const { return raw_; }

    operator double() const { return static_cast<double>(raw_) / static_cast<double>(kScale); }

    friend Fixed operator+(Fixed a, Fixed b) { return from_raw(a.raw_ + b.raw_); }
    friend Fixed operator-(Fixed a, Fixed b) { return from_raw(a.raw_ - b.raw_); }
    friend Fixed operator*(Fixed a, Fixed b);
    friend Fixed operator/(Fixed a, Fixed b);
    friend bool operator==(Fixed a, Fixed b) { return a.raw_ == b.raw_; }
    friend std::strong_ordering operator<=>(Fixed a, Fixed b) { return a.raw_ <=> b.raw_; }

private:
    static constexpr std::int64_t kScale = 1000000;
    std::int64_t raw_ = 0;
};
