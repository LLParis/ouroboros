#pragma once
#include <concepts>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "ini.hpp"

class SettingsError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// The name under which Settings knows the entry `key` of `section`:
// "<section>.<key>", and just "<key>" for the section named "".
std::string setting_name(const std::string& section, const std::string& key);

// ---------------------------------------------------------------------------
// Typed access to the entries of a document
//
//   G1  Every entry is a setting, known by its name (see setting_name).
//       names() lists them in alphabetical order.
//   G2  text(name) is the value with its references expanded. "${other}" is
//       replaced by text("other"), so references inside the text that is put
//       in are expanded too, to any depth. "$$" stands for one '$'. A '$'
//       followed by anything else is an ordinary character.
//   G3  SettingsError for: a name that is no setting; a "${" that is never
//       closed; a reference to a name that is no setting; and a setting whose
//       expansion would need its own text, directly or through other
//       settings. In the last two cases what() contains the name that is
//       missing, or the name of a setting on the loop.
//   G4  get<T>(name) reads text(name) as a T. T may be std::string (the text
//       itself), bool, double, or any integer type.
//         bool     true/false, yes/no, on/off, 1/0, in any mix of letter case
//         integer  an optional '+' or '-' and decimal digits; the number must
//                  fit T, for every integer type up to 64 bits, signed or not
//         double   a decimal number as strtod reads it
//       The whole text has to be the value. Anything else is SettingsError.
//   G5  get_or<T>(name, fallback) is the fallback when there is no setting of
//       that name, and only then. A setting that exists is read exactly as
//       get<T> reads it, errors included.
// ---------------------------------------------------------------------------
class Settings {
public:
    explicit Settings(const Document& document);

    bool has(const std::string& name) const { return values_.count(name) != 0; }
    std::vector<std::string> names() const;
    std::string text(const std::string& name) const;

    template <typename T>
    T get(const std::string& name) const = delete;

    template <typename T>
    T get_or(const std::string& name, T fallback) const {
        try {
            return get<T>(name);
        } catch (const SettingsError&) {
            return fallback;
        }
    }

private:
    // A decimal integer as sign and magnitude.
    struct Integer {
        bool negative;
        unsigned long long magnitude;
    };

    bool boolean(const std::string& name) const;
    Integer integer(const std::string& name) const;
    double real(const std::string& name) const;

    std::map<std::string, std::string> values_;
};

template <>
std::string Settings::get<std::string>(const std::string& name) const;
template <>
bool Settings::get<bool>(const std::string& name) const;
template <>
long Settings::get<long>(const std::string& name) const;
template <>
double Settings::get<double>(const std::string& name) const;
