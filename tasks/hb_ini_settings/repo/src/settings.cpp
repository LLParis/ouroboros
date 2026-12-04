#include "settings.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace {

std::string setting_name(const std::string& section, const std::string& key) {
    return section.empty() ? key : section + "." + key;
}

using Values = std::map<std::string, std::string>;

const std::string& raw_value(const Values& values, const std::string& name) {
    const auto found = values.find(name);
    if (found == values.end()) throw SettingsError("there is no setting '" + name + "'");
    return found->second;
}

// The value of `name` with its references expanded. `open` holds the names
// whose expansion is under way.
std::string expanded(const Values& values, const std::string& name, std::vector<std::string>& open) {
    const std::string& raw = raw_value(values, name);
    if (std::find(open.begin(), open.end(), name) != open.end()) {
        throw SettingsError("setting '" + name + "' needs its own text");
    }
    open.push_back(name);
    std::string out;
    for (std::size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '$' && i + 1 < raw.size() && raw[i + 1] == '$') {
            out += '$';
            ++i;
        } else if (raw[i] == '$' && i + 1 < raw.size() && raw[i + 1] == '{') {
            const std::size_t close = raw.find('}', i + 2);
            if (close == std::string::npos) throw SettingsError("a reference in '" + name + "' is not closed");
            const std::string other = raw.substr(i + 2, close - i - 2);
            out += raw_value(values, other);
            i = close;
        } else {
            out += raw[i];
        }
    }
    open.pop_back();
    return out;
}

}  // namespace

Settings::Settings(const Document& document) {
    for (const Section& section : document.sections) {
        for (const Entry& entry : section.entries) {
            values_[section.name + "." + entry.key] = entry.value;
        }
    }
}

std::vector<std::string> Settings::names() const {
    std::vector<std::string> out;
    for (const auto& [name, value] : values_) out.push_back(name);
    return out;
}

std::string Settings::text(const std::string& name) const {
    std::vector<std::string> open;
    return expanded(values_, name, open);
}

bool Settings::boolean(const std::string& name) const {
    std::string word = text(name);
    for (char& c : word) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (word == "true" || word == "yes" || word == "on" || word == "1") return true;
    if (word == "false" || word == "no" || word == "off" || word == "0") return false;
    throw SettingsError("the value of '" + name + "' is not a flag");
}

Settings::Integer Settings::integer(const std::string& name) const {
    const std::string digits = text(name);
    Integer value{false, 0};
    std::size_t i = 0;
    if (!digits.empty() && (digits[0] == '+' || digits[0] == '-')) {
        value.negative = digits[0] == '-';
        i = 1;
    }
    if (i == digits.size()) throw SettingsError("the value of '" + name + "' is not an integer");
    for (; i < digits.size(); ++i) {
        if (digits[i] < '0' || digits[i] > '9') throw SettingsError("the value of '" + name + "' is not an integer");
        const unsigned long long digit = static_cast<unsigned long long>(digits[i] - '0');
        if (value.magnitude > (std::numeric_limits<unsigned long long>::max() - digit) / 10) {
            throw SettingsError("the value of '" + name + "' is too large");
        }
        value.magnitude = value.magnitude * 10 + digit;
    }
    return value;
}

double Settings::real(const std::string& name) const {
    const std::string number = text(name);
    char* end = nullptr;
    const double value = std::strtod(number.c_str(), &end);
    if (number.empty() || std::isspace(static_cast<unsigned char>(number[0])) || *end != '\0') {
        throw SettingsError("the value of '" + name + "' is not a number");
    }
    return value;
}

template <>
std::string Settings::get<std::string>(const std::string& name) const {
    return text(name);
}

template <>
bool Settings::get<bool>(const std::string& name) const {
    return boolean(name);
}

template <>
long Settings::get<long>(const std::string& name) const {
    const Integer value = integer(name);
    return static_cast<long>(value.negative ? 0ULL - value.magnitude : value.magnitude);
}

template <>
double Settings::get<double>(const std::string& name) const {
    return real(name);
}
