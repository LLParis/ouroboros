#pragma once
#include <string>
#include <vector>

#include "show.hpp"

namespace show {

// A table of text cells.
class Table {
public:
    explicit Table(std::vector<std::string> headers);

    // Adds a row whose cells are the texts of the arguments.
    template <class... Cells>
    void add_row(const Cells&... cells) {
        rows_.push_back({to_text(cells)...});
    }

    // The header line and then one line per row, each ended by '\n'. The cells of a line
    // are separated by " | ", and every cell but the last of its line is padded with
    // spaces on the right to the width of the widest cell of its column.
    std::string render() const;

private:
    std::vector<std::vector<std::string>> rows_;
};

}  // namespace show
