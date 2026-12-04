#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "filter.hpp"

namespace flt {

// A chain of filters taken from flt::registry().
//
// A spec is a list of filter names separated by '|'. Spaces and tabs around a name are
// not part of it. A spec that is empty, or holds nothing but spaces and tabs, describes
// the empty pipeline. In every other spec each piece between separators (and before the
// first and after the last separator) must name a registered filter, so "trim||upper"
// and "trim|" are not valid.
class Pipeline {
public:
    // Makes this pipeline the one the spec describes and returns true. When the spec is
    // not valid, returns false and the pipeline is exactly what it was before the call.
    bool parse(const std::string& spec);

    // The text after every stage has been applied, first stage first. The empty pipeline
    // returns the text unchanged. Stages are fixed when parse succeeds: a pipeline keeps
    // working, unchanged, when filters are later removed from or added to the registry.
    std::string apply(const std::string& text) const;

    // The canonical names of the stages (see Registry) joined by " | ", for example
    // "trim | upper". The empty pipeline gives "".
    std::string describe() const;

    std::size_t size() const { return stages_.size(); }

private:
    std::vector<std::string> names_;
    std::vector<std::shared_ptr<const Filter>> stages_;
};

}  // namespace flt
