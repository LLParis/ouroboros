#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "ser/concepts.hpp"
#include "ser/text.hpp"

// JSON text for C++ values.
//
// ser::to_text(v) gives the JSON text of v. The text depends on the category of the type
// of v. The categories are tried in the order below and the first one that fits decides;
// a type that fits none of them is not accepted.
//
//   1. Described types: class types T for which the call serialize_fields(w, v), with w a
//      ser::FieldWriter& and v a const T&, is valid with a function that argument-dependent
//      lookup finds (one declared in the namespace of T, or a friend defined inside T).
//      Text: {"name":value,...}, one member for each FieldWriter::field call, in call
//      order; {} when there is none. A described type is described even when it also
//      fits a later category (a range, a type that converts to std::string_view, ...).
//   2. bool: true or false.
//   3. char: a string of that one character, as text::quote writes it. signed char,
//      unsigned char (so also std::int8_t and std::uint8_t) and every other integer type:
//      the number in decimal.
//   4. Floating point: text::number of the value.
//   5. Strings: every type that converts to std::string_view, among them std::string,
//      std::string_view, const char* and char arrays such as string literals. Text:
//      text::quote of the characters; for a char array, of those before the first '\0'.
//      A null const char* gives null.
//   6. std::optional<U>: null when empty, otherwise the text of the value it holds.
//   7. Maps: ranges whose type names both key_type and mapped_type (std::map,
//      std::unordered_map, std::multimap, ...). Text: {key:value,...} in iteration
//      order. A key whose text is a JSON string is written as it is; for any other key,
//      text::quote of its text is written, so the key 1 gives "1" and the key true gives
//      "true".
//   8. Sequences: every other range, among them C arrays and std::array. Text:
//      [a,b,...] in iteration order; [] when empty.
//   9. Tuple-like types that are not ranges (std::pair, std::tuple). Text: [a,b,...] in
//      element order; [] for std::tuple<>.
//
// Categories combine to any depth and in any order: a vector of optional maps, a map
// whose values are pairs that hold described types, an optional vector, and so on. A type
// that holds other values (6 to 9) is accepted exactly when every type of value it holds
// is accepted.
//
// ser::serializable<T> is true exactly when ser::to_text accepts a const T&.
//
// ser::FieldWriter collects the members of a described value. field(name, value) adds a
// member: text::quote of name, then the text of value. value may be of any type that
// ser::to_text accepts.

namespace ser {

class FieldWriter {
public:
    template <class V>
    void field(std::string_view name, const V& value);

    std::string text() const { return out_ + "}"; }

private:
    std::string out_ = "{";
};

inline std::string to_text(bool v) { return v ? "true" : "false"; }

template <std::integral T>
std::string to_text(T v) {
    return std::to_string(v);
}

template <std::floating_point T>
std::string to_text(T v) {
    return text::number(v);
}

inline std::string to_text(std::string_view s) { return text::quote(s); }

template <sequence R>
std::string to_text(const R& range) {
    std::string out = "[";
    bool first = true;
    for (const auto& element : range) {
        if (!first) out += ",";
        first = false;
        out += to_text(element);
    }
    return out + "]";
}

template <map_like M>
std::string to_text(const M& map) {
    std::string out = "{";
    bool first = true;
    for (const auto& [key, value] : map) {
        if (!first) out += ",";
        first = false;
        out += to_text(key);
        out += ":";
        out += to_text(value);
    }
    return out + "}";
}

template <class T>
std::string to_text(const std::optional<T>& value) {
    return value ? to_text(*value) : "null";
}

template <tuple_like T>
std::string to_text(const T& tuple) {
    std::string out = "[";
    bool first = true;
    std::apply(
        [&](const auto&... element) {
            ((out += (first ? "" : ","), first = false, out += to_text(element)), ...);
        },
        tuple);
    return out + "]";
}

template <described T>
std::string to_text(const T& value) {
    FieldWriter writer;
    serialize_fields(writer, value);
    return writer.text();
}

template <class T>
concept serializable = requires(const T& v) { to_text(v); };

template <class V>
void FieldWriter::field(std::string_view name, const V& value) {
    if (out_.size() > 1) out_ += ",";
    out_ += "\"" + std::string(name) + "\":";
    out_ += to_text(value);
}

}  // namespace ser
