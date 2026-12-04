#include "table.hpp"

#include <cstddef>
#include <utility>

namespace show {

Table::Table(std::vector<std::string> headers) { rows_.push_back(std::move(headers)); }

std::string Table::render() const {
    std::vector<std::size_t> widths;
    for (const auto& row : rows_) {
        if (row.size() > widths.size()) widths.resize(row.size(), 0);
        for (std::size_t i = 0; i < row.size(); ++i) {
            if (row[i].size() > widths[i]) widths[i] = row[i].size();
        }
    }
    std::string out;
    for (const auto& row : rows_) {
        for (std::size_t i = 0; i < row.size(); ++i) {
            out += row[i];
            if (i + 1 < row.size()) {
                out += std::string(widths[i] - row[i].size(), ' ');
                out += " | ";
            }
        }
        out += '\n';
    }
    return out;
}

}  // namespace show
