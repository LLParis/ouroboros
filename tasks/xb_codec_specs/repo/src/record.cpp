#include "record.hpp"

#include <utility>

namespace wire {

std::string Record::raw(const std::string& key) const {
    const auto it = values_.find(key);
    return it == values_.end() ? "" : it->second;
}

std::string Record::dump() const {
    std::string out;
    for (const auto& item : values_) out += item.first + "=" + item.second + "\n";
    return out;
}

bool Record::load(const std::string& text) {
    std::map<std::string, std::string> values;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(start, end - start);
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos || equals == 0) return false;
        values[line.substr(0, equals)] = line.substr(equals + 1);
        start = end + 1;
    }
    values_ = std::move(values);
    return true;
}

}  // namespace wire
