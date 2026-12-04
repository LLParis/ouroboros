#pragma once
#include <concepts>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>

namespace ser {

class FieldWriter;

template <class T>
void serialize_fields(FieldWriter&, const T&) = delete;

// The categories of include/ser/serialize.hpp.

template <class T>
concept described = requires(FieldWriter& w, const T& v) { ser::serialize_fields(w, v); };

template <class T>
concept string_like = std::same_as<T, std::string> || std::same_as<T, std::string_view>;

template <class T>
concept sequence = std::ranges::input_range<T> && !string_like<T>;

template <class T>
concept map_like = std::ranges::range<T> && requires {
    typename T::key_type;
    typename T::mapped_type;
};

template <class T>
concept tuple_like = requires { std::tuple_size<T>::value; };

}  // namespace ser
