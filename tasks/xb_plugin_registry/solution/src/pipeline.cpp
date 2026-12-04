#include "pipeline.hpp"

#include <utility>

#include "registry.hpp"

namespace flt {

namespace {

// The text without spaces and tabs at either end.
std::string strip(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t");
    if (first == std::string::npos) return "";
    const std::size_t last = text.find_last_not_of(" \t");
    return text.substr(first, last - first + 1);
}

}  // namespace

bool Pipeline::parse(const std::string& spec) {
    std::vector<std::string> names;
    std::vector<std::shared_ptr<const Filter>> stages;
    if (!strip(spec).empty()) {
        std::size_t start = 0;
        while (true) {
            const std::size_t bar = spec.find('|', start);
            const std::size_t count = bar == std::string::npos ? std::string::npos : bar - start;
            const std::string word = strip(spec.substr(start, count));
            const Entry* entry = registry().find(word);
            if (entry == nullptr) return false;
            names.push_back(entry->name);
            stages.push_back(entry->make());
            if (bar == std::string::npos) break;
            start = bar + 1;
        }
    }
    names_ = std::move(names);
    stages_ = std::move(stages);
    return true;
}

std::string Pipeline::apply(const std::string& text) const {
    std::string out = text;
    for (const auto& stage : stages_) out = stage->apply(out);
    return out;
}

std::string Pipeline::describe() const {
    std::string out;
    for (const std::string& name : names_) {
        if (!out.empty()) out += " | ";
        out += name;
    }
    return out;
}

}  // namespace flt
