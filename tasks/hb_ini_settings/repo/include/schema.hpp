#pragma once
#include <string>
#include <vector>

#include "settings.hpp"

enum class Kind { Text, Flag, Integer, Real };

// What one setting has to look like. low and high bound an Integer, both
// included, and mean nothing for the other kinds.
struct Rule {
    std::string name;
    Kind kind;
    bool required;
    long long low = 0;
    long long high = 0;
};

// Checks settings against rules and returns one line per problem,
// "<name>: <problem>", in alphabetical order of the names. No line means the
// settings are valid.
//
//   C1  A setting that a rule requires and that does not exist: "missing".
//       A setting that is not required and does not exist is no problem.
//   C2  A setting named by a rule whose text cannot be expanded (rule G3 of
//       include/settings.hpp): "unresolved", whatever its kind.
//   C3  Otherwise, a setting that cannot be read as the kind of its rule:
//       "not a flag", "not an integer" or "not a number"; and an integer
//       outside its bounds: "out of range". Every text is a valid Text.
//   C4  A setting that no rule names: "unknown".
//
// Every problem is reported, never just the first one found, and a setting
// has at most one line.
std::vector<std::string> check(const Settings& settings, const std::vector<Rule>& rules);
