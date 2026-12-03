#pragma once
#include <string>
#include <vector>

// Helpers for instrument dials. Several translation units of one program include this
// header, and each of them may call anything declared here.

// A raw reading limited to what a dial can show, 0 to 100.
inline int clamp_reading(int raw) {
    if (raw < 0) return 0;
    if (raw > 100) return 100;
    return raw;
}

// The unit printed after a value of type T: nothing in general, "C" for int (whole
// degrees) and "bar" for double (pressure).
template <typename T>
std::string unit_suffix() {
    return "";
}

template <>
inline std::string unit_suffix<int>() {
    return "C";
}

template <>
inline std::string unit_suffix<double>() {
    return "bar";
}

// The mean of the readings, each one clamped first, rounded to the nearest whole number
// with halves going up. 0 for an empty list.
int average_reading(const std::vector<int>& raw);

// How full a tank is, as a whole percentage rounded down, so that 100 means completely
// full and nothing less. used is between 0 and capacity, and capacity is positive.
int percent_full(int used, int capacity);
