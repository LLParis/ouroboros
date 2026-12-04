#pragma once
#include <memory>
#include <string>

namespace flt {

// A text filter: turns one string into another and keeps no state between calls.
class Filter {
public:
    virtual ~Filter() = default;
    virtual std::string apply(const std::string& text) const = 0;
};

// Makes a new filter. A factory never returns nullptr.
using Factory = std::unique_ptr<Filter> (*)();

}  // namespace flt
