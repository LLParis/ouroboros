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

namespace detail {

template <class T>
concept has_fields = requires(FieldWriter& w, const T& v) { serialize_fields(w, v); };

template <class T>
struct is_optional : std::false_type {};
template <class T>
struct is_optional<std::optional<T>> : std::true_type {};

}  // namespace detail

// The categories of include/ser/serialize.hpp. Each type fits at most one of them.

template <class T>
concept described = detail::has_fields<T>;

template <class T>
concept boolean = !described<T> && std::same_as<T, bool>;

template <class T>
concept character = !described<T> && std::same_as<T, char>;

template <class T>
concept integer = !described<T> && std::integral<T> && !std::same_as<T, bool> &&
                  !std::same_as<T, char>;

template <class T>
concept floating = !described<T> && std::floating_point<T>;

template <class T>
concept string_like = !described<T> && std::convertible_to<const T&, std::string_view>;

template <class T>
concept optional_like = !described<T> && detail::is_optional<T>::value;

template <class T>
concept map_like = !described<T> && !string_like<T> && std::ranges::input_range<const T> &&
                   requires {
                       typename T::key_type;
                       typename T::mapped_type;
                   };

template <class T>
concept sequence = !described<T> && !string_like<T> && !map_like<T> &&
                   std::ranges::input_range<const T>;

template <class T>
concept tuple_like = !described<T> && !std::ranges::range<const T> &&
                     requires { std::tuple_size<T>::value; };

}  // namespace ser
