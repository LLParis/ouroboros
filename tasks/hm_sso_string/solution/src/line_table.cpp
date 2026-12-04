#include "line_table.hpp"

#include <stdexcept>

LineTable::LineTable(std::string_view text) {
    std::size_t start = 0;
    for (;;) {
        const std::size_t end = text.find('\n', start);
        if (end == std::string_view::npos) {
            lines_.emplace_back(text.substr(start));
            break;
        }
        lines_.emplace_back(text.substr(start, end - start));
        start = end + 1;
    }
}

SsoText& LineTable::at(std::size_t i) {
    if (i >= lines_.size()) throw std::out_of_range("LineTable: no such line");
    return lines_[i];
}

std::string_view LineTable::line(std::size_t i) const {
    if (i >= lines_.size()) throw std::out_of_range("LineTable: no such line");
    return lines_[i].view();
}

void LineTable::append_to(std::size_t i, std::string_view text) { at(i).append(text); }

void LineTable::split(std::size_t i, std::size_t col) {
    SsoText& source = at(i);
    if (col > source.size()) throw std::out_of_range("LineTable::split");
    SsoText rest(source.view().substr(col));
    source.erase(col);
    lines_.insert(lines_.begin() + static_cast<std::ptrdiff_t>(i) + 1, std::move(rest));
}

void LineTable::join(std::size_t i) {
    if (i >= lines_.size() || i + 1 >= lines_.size()) throw std::out_of_range("LineTable::join");
    lines_[i].append(lines_[i + 1].view());
    lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i) + 1);
}

void LineTable::duplicate(std::size_t i) {
    SsoText copy(at(i));
    lines_.insert(lines_.begin() + static_cast<std::ptrdiff_t>(i) + 1, std::move(copy));
}

void LineTable::remove(std::size_t i) {
    at(i);
    lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i));
    if (lines_.empty()) lines_.emplace_back();
}

void LineTable::swap_lines(std::size_t i, std::size_t j) {
    SsoText& a = at(i);
    SsoText& b = at(j);
    if (&a == &b) return;
    SsoText keep(std::move(a));
    a = std::move(b);
    b = std::move(keep);
}

void LineTable::indent(std::size_t i, std::size_t width) {
    SsoText& target = at(i);
    target.insert(0, std::string(width, ' '));
}

bool LineTable::find(std::string_view needle, std::size_t& line, std::size_t& col) const {
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        const std::size_t at_col = lines_[i].view().find(needle);
        if (at_col != std::string_view::npos) {
            line = i;
            col = at_col;
            return true;
        }
    }
    return false;
}

std::size_t LineTable::total_bytes() const {
    std::size_t total = lines_.size() - 1;
    for (const SsoText& l : lines_) total += l.size();
    return total;
}

std::string LineTable::text() const {
    std::string out;
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (i > 0) out += '\n';
        out += lines_[i].view();
    }
    return out;
}

