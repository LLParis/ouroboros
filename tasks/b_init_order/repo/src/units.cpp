#include "units.hpp"

#include <map>

static const std::map<std::string, double> kFactors = {
    {"s", 1.0}, {"min", 60.0}, {"h", 3600.0}, {"m", 1.0}, {"km", 1000.0},
};

static const Alias kAliases[] = {{"sec", "s"}, {"minute", "min"}, {"hour", "h"}};

double factor_of(const std::string& unit) { return kFactors.at(unit); }

double convert(double value, const std::string& from, const std::string& to) {
    ++convert_calls;
    return value * factor_of(from) / factor_of(to);
}

const Alias* find_alias(const std::string& name) {
    for (const Alias& alias : kAliases) {
        if (name == alias.name) {
            return &alias;
        }
    }
    return &kNoAlias;
}
