#pragma once
#include <memory>

#include "filter.hpp"
#include "registry.hpp"

// Self-registration of filters.
//
//     REGISTER_FILTER(Type, "name", priority);
//
// adds a filter that makes default-constructed objects of `Type` to flt::registry()
// before main starts. Rules that every use may rely on:
//
//   * It is written at namespace scope: at global scope or inside any namespace, named
//     or unnamed. A source line holds at most one use.
//   * A translation unit may hold any number of uses, in a source file or in a header
//     that several source files include.
//   * `Type` is any type name that is valid at the place of use, including a qualified
//     one such as client::Shout.
//   * The same type may be registered more than once under different names.
//   * A use never stops the program. When the registry refuses it (see Registry::add),
//     the refusal is counted and startup carries on.

namespace flt {

namespace detail {

// A new default-constructed T, as a Filter.
template <class T>
std::unique_ptr<Filter> make_filter() {
    return std::make_unique<T>();
}

inline int& conflict_slot() {
    static int refused = 0;
    return refused;
}

}  // namespace detail

// How many REGISTER_FILTER uses the registry has refused so far, counted over the whole
// program: every translation unit reports the same number.
inline int registration_conflicts() { return detail::conflict_slot(); }

// The object behind REGISTER_FILTER.
struct Registrar {
    Registrar(const char* name, int priority, Factory make) {
        if (!registry().add(name, priority, make)) ++detail::conflict_slot();
    }
};

}  // namespace flt

#define FLT_JOIN_AGAIN(a, b) a##b
#define FLT_JOIN(a, b) FLT_JOIN_AGAIN(a, b)

#define REGISTER_FILTER(Type, name, priority)                            \
    static const ::flt::Registrar FLT_JOIN(flt_registrar_at_, __LINE__)( \
        name, priority, &::flt::detail::make_filter<Type>)
