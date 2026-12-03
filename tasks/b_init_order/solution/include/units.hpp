#pragma once
#include <string>

// Everything declared here may be used during the static initialization of any
// translation unit, whatever order the objects are linked in.

// The factor that converts unit to its base unit (s for time, m for length).
// Throws std::out_of_range for an unknown unit.
double factor_of(const std::string& unit);

double convert(double value, const std::string& from, const std::string& to);

// How many times convert() has run in the whole program.
inline int convert_calls = 0;

struct Alias {
    const char* name;
    const char* unit;
};

// find_alias returns the matching alias, or &kNoAlias if there is none. Callers in any
// translation unit compare the result with &kNoAlias.
inline constexpr Alias kNoAlias{"", ""};
const Alias* find_alias(const std::string& name);

// Numbers unique across the whole program, counting up by one.
inline int next_ticket() {
    static int last = 0;
    return ++last;
}

// A ticket taken by the library itself.
int preset_ticket();

// The default timeout: 5 minutes, in seconds.
double default_timeout_seconds();
