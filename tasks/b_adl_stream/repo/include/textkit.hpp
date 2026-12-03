#pragma once
#include <cstddef>
#include <functional>
#include <ostream>
#include <sstream>
#include <string>
#include <utility>

// Generic helpers. They use a client type's operator<<, swap and hash_value the way the
// standard library uses such operations: with an unqualified call, written here, inside
// namespace kit.
namespace kit {

// Written to a stream, it produces `width` spaces.
struct Indent {
    int width;
};

inline std::ostream& operator<<(std::ostream& os, Indent indent) {
    for (int i = 0; i < indent.width; ++i) os << ' ';
    return os;
}

inline std::size_t hash_value(int value) { return static_cast<std::size_t>(value) * 2654435761u; }
inline std::size_t hash_value(const std::string& value) { return std::hash<std::string>{}(value); }

// The value as text, written with its operator<<.
template <typename T>
std::string to_text(const T& value) {
    std::ostringstream os;
    os << value;
    return os.str();
}

// Every item written with its operator<<, with sep between neighbours.
template <typename Range>
std::string join(const Range& items, const std::string& sep) {
    std::ostringstream os;
    bool first = true;
    for (const auto& item : items) {
        if (!first) os << sep;
        os << item;
        first = false;
    }
    return os.str();
}

// Leaves the smaller value (by operator<) in a and the other in b, exchanging them with
// the type's own swap when it has one.
template <typename T>
void put_in_order(T& a, T& b) {
    using std::swap;
    if (b < a) swap(a, b);
}

// One hash for a whole sequence, built from hash_value of each item in order.
template <typename Range>
std::size_t hash_all(const Range& items) {
    std::size_t seed = 0;
    for (const auto& item : items) seed = seed * 31 + hash_value(item);
    return seed;
}

}  // namespace kit
