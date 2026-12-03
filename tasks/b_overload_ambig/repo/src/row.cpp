#include "row.hpp"

#include <cstdio>

Row& Row::add(double value) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.2f", value);
    cells_.push_back(buf);
    return *this;
}

Row& Row::add(std::string_view text) {
    cells_.push_back('"' + std::string(text) + '"');
    return *this;
}

Row& Row::add(std::int64_t value) {
    cells_.push_back(std::to_string(value));
    return *this;
}

Row& Row::add(bool flag) {
    cells_.push_back(flag ? "yes" : "no");
    return *this;
}

std::string Row::str() const {
    std::string out;
    for (std::size_t i = 0; i < cells_.size(); ++i) {
        if (i != 0) out += ',';
        out += cells_[i];
    }
    return out;
}
