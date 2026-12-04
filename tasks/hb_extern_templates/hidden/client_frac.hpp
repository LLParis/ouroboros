#pragma once
#include <numeric>

#include "linalg/matrix.hpp"

// An exact fraction. It offers exactly what rule E1 asks of an element type.
struct Frac {
    long num = 0;
    long den = 1;

    Frac() = default;
    explicit Frac(long n, long d = 1) : num(n), den(d) {
        if (den < 0) {
            num = -num;
            den = -den;
        }
        const long g = std::gcd(num, den);
        if (g > 1) {
            num /= g;
            den /= g;
        }
    }
    friend Frac operator+(const Frac& a, const Frac& b) { return Frac(a.num * b.den + b.num * a.den, a.den * b.den); }
    friend Frac operator-(const Frac& a, const Frac& b) { return Frac(a.num * b.den - b.num * a.den, a.den * b.den); }
    friend Frac operator*(const Frac& a, const Frac& b) { return Frac(a.num * b.num, a.den * b.den); }
    friend bool operator==(const Frac& a, const Frac& b) { return a.num == b.num && a.den == b.den; }
};

extern template class linalg::Vector<Frac>;
extern template class linalg::Matrix<Frac>;
extern template linalg::Vector<Frac> linalg::operator*(const linalg::Matrix<Frac>&, const linalg::Vector<Frac>&);
