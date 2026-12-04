#pragma once
#include <string>
#include <type_traits>
#include <utility>

// ---------------------------------------------------------------------------
// Keys
//
//   K1  tally counts, groups, compares and lists values by their key. The key
//       of a value v is the result of key_of(v), with key_of looked up in
//       namespace tally and, for a value of class type, in the namespace of
//       that type.
//   K2  The key of a std::string is the same text in lower case.
//   K3  A type of client code gives its values a key by declaring key_of in
//       its own namespace. That key_of is used even when it is declared after
//       the tally headers have been included.
//   K4  A value of any other type is its own key.
//   K5  These rules hold in every translation unit, whichever tally headers
//       it includes and in whatever order it includes them.
//
// key_type<T> is the type of the key of a T, and key(v) is the key of v.
// ---------------------------------------------------------------------------

namespace tally {

std::string key_of(const std::string& text);

template <typename T>
const T& key_of(const T& value) {
    return value;
}

template <typename T>
using key_type = std::decay_t<decltype(key_of(std::declval<const T&>()))>;

template <typename T>
key_type<T> key(const T& value) {
    return key_of(value);
}

}  // namespace tally
