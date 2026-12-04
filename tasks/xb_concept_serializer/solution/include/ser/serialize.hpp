#pragma once
#include <cstddef>
#include <optional>
#include <ranges>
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

namespace detail {

// Every write overload takes a tag first, so that argument-dependent lookup finds all of
// them from any instantiation, whatever order they are declared in.
struct tag {};

template <class T>
concept writable = requires(std::string& out, const T& v) { write(tag{}, out, v); };

template <class T, std::size_t... I>
constexpr bool elements_writable(std::index_sequence<I...>) {
    return (writable<std::remove_cvref_t<std::tuple_element_t<I, T>>> && ...);
}

template <described T>
void write(tag, std::string& out, const T& value) {
    FieldWriter writer;
    serialize_fields(writer, value);
    out += writer.text();
}

template <boolean T>
void write(tag, std::string& out, const T& value) {
    out += value ? "true" : "false";
}

template <character T>
void write(tag, std::string& out, const T& value) {
    out += text::quote(std::string_view(&value, 1));
}

template <integer T>
void write(tag, std::string& out, const T& value) {
    out += std::to_string(value);
}

template <floating T>
void write(tag, std::string& out, const T& value) {
    out += text::number(static_cast<double>(value));
}

template <string_like T>
void write(tag, std::string& out, const T& value) {
    if constexpr (std::is_pointer_v<T>) {
        if (value == nullptr) {
            out += "null";
            return;
        }
    }
    out += text::quote(std::string_view(value));
}

template <optional_like T>
    requires writable<typename T::value_type>
void write(tag t, std::string& out, const T& value) {
    if (value)
        write(t, out, *value);
    else
        out += "null";
}

template <map_like T>
    requires writable<std::remove_cvref_t<typename T::key_type>> &&
             writable<typename T::mapped_type>
void write(tag t, std::string& out, const T& map) {
    out += '{';
    bool first = true;
    for (const auto& [key, value] : map) {
        if (!first) out += ',';
        first = false;
        std::string key_text;
        write(t, key_text, key);
        if (key_text.empty() || key_text.front() != '"') key_text = text::quote(key_text);
        out += key_text;
        out += ':';
        write(t, out, value);
    }
    out += '}';
}

template <sequence T>
    requires writable<std::ranges::range_value_t<const T>>
void write(tag t, std::string& out, const T& range) {
    out += '[';
    bool first = true;
    for (const auto& element : range) {
        if (!first) out += ',';
        first = false;
        write(t, out, element);
    }
    out += ']';
}

template <tuple_like T>
    requires(elements_writable<T>(std::make_index_sequence<std::tuple_size_v<T>>{}))
void write(tag t, std::string& out, const T& tuple) {
    out += '[';
    std::apply(
        [&](const auto&... element) {
            std::size_t index = 0;
            ((out += (index++ == 0 ? "" : ","), write(t, out, element)), ...);
        },
        tuple);
    out += ']';
}

}  // namespace detail

template <class T>
    requires detail::writable<T>
std::string to_text(const T& value) {
    std::string out;
    write(detail::tag{}, out, value);
    return out;
}

template <class T>
concept serializable = requires(const T& v) { ser::to_text(v); };

template <class V>
void FieldWriter::field(std::string_view name, const V& value) {
    if (out_.size() > 1) out_ += ',';
    out_ += text::quote(name);
    out_ += ':';
    out_ += to_text(value);
}

}  // namespace ser
