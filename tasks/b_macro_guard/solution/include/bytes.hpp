// Byte-count helpers.
//
// Every header in include/ compiles when it is the only include of a translation unit,
// when it is included more than once, and in any order with the other headers and with
// standard headers.
//
// KIB, MIB, ROUND_UP, LESSER and PERCENT are used like functions: any expression may be
// an argument, the result may be part of any larger expression, each argument is
// evaluated exactly once, and each of them can be used in a constant expression (an
// array size, a static_assert). Those five names, Extent and end_of are everything this
// header adds: it does not change what any other name means in code that includes it.
#ifndef BYTES_HPP
#define BYTES_HPP

// n kibibytes, in bytes.
constexpr long KIB(long n) { return n * 1024; }

// n mebibytes, in bytes.
constexpr long MIB(long n) { return KIB(n) * 1024; }

// n rounded up to the next multiple of step (n >= 0, step > 0).
constexpr long ROUND_UP(long n, long step) { return (n + step - 1) / step * step; }

// The smaller of two values of the same type.
template <typename T>
constexpr T LESSER(T a, T b) {
    return a < b ? a : b;
}

// part as a whole percentage of whole (whole > 0), rounded down and kept within 0..100.
constexpr int PERCENT(long part, long whole) {
    const long percent = part * 100 / whole;
    return static_cast<int>(percent < 0 ? 0 : percent > 100 ? 100 : percent);
}

// A run of bytes in a file.
struct Extent {
    long offset;
    long length;
};

// The offset just past the extent.
inline long end_of(const Extent& extent) { return extent.offset + extent.length; }

#endif
