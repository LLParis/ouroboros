#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "store.hpp"

namespace kv {

// Queries (libquery.a).

// The keys that begin with `prefix`, in ascending order.
std::vector<std::string> keys_with_prefix(const Store& store, const std::string& prefix);

// The keys k with first <= k < last, in ascending order. Nothing when first >= last.
std::vector<std::string> key_range(const Store& store, const std::string& first, const std::string& last);

// How many keys hold exactly `value`.
std::size_t count_value(const Store& store, const std::string& value);

// Exporters (libquery.a). An exporter writes the whole content of a store as text.
//
// Every exporter that is part of libquery.a is available, under its name, in every
// program that is linked with the library, whether or not the program mentions any of
// its functions.
//
//   "json"  {"<key>":"<value>","<key>":"<value>"} with the keys in ascending order and
//           no spaces. Inside a value, a double quote and a backslash are preceded by a
//           backslash. The empty store is {}.
//
//   "csv"   One line per key, in ascending order: <key>,<value> and a '\n'. A value that
//           holds a comma, a double quote or a line break is wrapped in double quotes,
//           and every double quote inside it is written twice; any other value is
//           written as it is. The empty store is "".
using Exporter = std::string (*)(const Store&);

// Adds an exporter. Returns false and changes nothing when the name is taken.
bool register_exporter(const std::string& name, Exporter exporter);

// The exporter with that name, or nullptr.
Exporter find_exporter(const std::string& name);

// The names of all exporters in ascending order.
std::vector<std::string> exporter_names();

// The name of the format a Store uses when none is named: "json".
std::string default_format();

}  // namespace kv
