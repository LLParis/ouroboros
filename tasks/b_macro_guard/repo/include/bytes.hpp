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
#define BYTES_HPP_

// n kibibytes, in bytes.
#define KIB(n) n * 1024

// n mebibytes, in bytes.
#define MIB(n) KIB(n) * 1024

// n rounded up to the next multiple of step (n >= 0, step > 0).
#define ROUND_UP(n, step) (n + step - 1) / step * step

// The smaller of two values of the same type.
#define LESSER(a, b) a < b ? a : b

#define clamp(v, lo, hi) v < lo ? lo : v > hi ? hi : v

// part as a whole percentage of whole (whole > 0), rounded down and kept within 0..100.
#define PERCENT(part, whole) clamp(part * 100 / whole, 0, 100)

// A run of bytes in a file.
struct Extent {
    long offset;
    long length;
};

// The offset just past the extent.
inline long end_of(const Extent& extent) { return extent.offset + extent.length; }

#endif
