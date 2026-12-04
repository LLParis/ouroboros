#pragma once
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "show_builtin.hpp"

// Text of values.
//
//     std::string show::to_text(const T& value);
//     std::string show::join(const Range& range, const std::string& separator);
//     void show::append(std::string& out, const T& value);
//
// to_text(value) is the text that append adds. Besides the types of show_builtin.hpp,
// these have a text:
//
//   std::vector<T>     "[" the elements separated by ", " "]"; the empty vector is "[]"
//   std::pair<A, B>    "(" first ", " second ")"
//   std::optional<T>   "none" when empty, otherwise its value
//
// Inside a vector, a pair or an optional a value is written in its element form: text
// (std::string, const char*, string literal) between double quotes, a char between
// single quotes, and a null const char* as (null) without quotes. Every other type looks
// inside a container as it does outside: [1, 2], ("nut", 12), ['a', 'b'], [none, 3].
//
// T, A and B are any types that have a text, in any combination and to any depth:
// a vector of pairs, an optional of a vector of optionals, and so on.
//
// A type of the application takes part by declaring, in the namespace of the type,
//
//     void append(std::string& out, const TheType& value);
//
// before the first use that needs it. It then has a text at top level, inside every
// container above and in join, wherever its namespace is, the global one included.
//
// join(range, separator) is the text of each element of the range, in the form it has
// outside a container, with the separator between neighbours. A range is anything a
// range-based for statement accepts: a standard container of any kind, a built-in array,
// a std::initializer_list. An empty range gives "".
//
// Any number of translation units of one program may include this header.

namespace show {

template <class T>
void append(std::string& out, const std::vector<T>& values);
template <class A, class B>
void append(std::string& out, const std::pair<A, B>& value);
template <class T>
void append(std::string& out, const std::optional<T>& value);

namespace detail {

template <class T>
void append_element(std::string& out, const T& value) {
    append(out, value);
}

inline void append_element(std::string& out, const std::string& value) {
    out += '"';
    out += value;
    out += '"';
}

inline void append_element(std::string& out, const char* value) {
    if (value == nullptr) {
        append(out, value);
    } else {
        append_element(out, std::string(value));
    }
}

inline void append_element(std::string& out, char value) {
    out += '\'';
    out += value;
    out += '\'';
}

}  // namespace detail

template <class T>
void append(std::string& out, const std::vector<T>& values) {
    out += '[';
    bool first = true;
    for (const auto& value : values) {
        if (!first) out += ", ";
        first = false;
        detail::append_element(out, value);
    }
    out += ']';
}

template <class A, class B>
void append(std::string& out, const std::pair<A, B>& value) {
    out += '(';
    detail::append_element(out, value.first);
    out += ", ";
    detail::append_element(out, value.second);
    out += ')';
}

template <class T>
void append(std::string& out, const std::optional<T>& value) {
    if (!value) {
        out += "none";
    } else {
        detail::append_element(out, *value);
    }
}

template <class T>
std::string to_text(const T& value) {
    std::string out;
    append(out, value);
    return out;
}

template <class Range>
std::string join(const Range& range, const std::string& separator) {
    std::string out;
    bool first = true;
    for (const auto& value : range) {
        if (!first) out += separator;
        first = false;
        append(out, value);
    }
    return out;
}

}  // namespace show
