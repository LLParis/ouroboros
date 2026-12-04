#include "cell_store.hpp"

#include <stdexcept>
#include <utility>

void CellStore::check(std::size_t i, std::size_t limit) const {
    if (i >= limit) throw std::out_of_range("CellStore: index out of range");
}

const std::string& CellStore::get(std::size_t i) const {
    check(i, cells_.size());
    return cells_[i];
}

// The record that undoes an overwrite of cell i, made before the overwrite.
UndoRecord CellStore::set_record(std::size_t i) {
    UndoRecord record{UndoKind::Set, i, cells_[i]};
    return record;
}

void CellStore::set(std::size_t i, const std::string& value) {
    check(i, cells_.size());
    std::string fresh(value);
    journal_.log(set_record(i));
    cells_[i] = std::move(fresh);
}

void CellStore::insert(std::size_t i, const std::string& value) {
    check(i, cells_.size() + 1);
    std::string fresh(value);
    journal_.log(UndoRecord{UndoKind::Insert, i, std::string()});
    cells_.insert(cells_.begin() + static_cast<std::ptrdiff_t>(i), std::move(fresh));
}

void CellStore::erase(std::size_t i) {
    check(i, cells_.size());
    journal_.log(UndoRecord{UndoKind::Erase, i, cells_[i]});
    cells_.erase(cells_.begin() + static_cast<std::ptrdiff_t>(i));
}

void CellStore::swap_cells(std::size_t i, std::size_t j) {
    check(i, cells_.size());
    check(j, cells_.size());
    if (i == j) return;
    journal_.log(UndoRecord{UndoKind::Swap, i, std::string(), j});
    std::swap(cells_[i], cells_[j]);
}

void CellStore::move_cell(std::size_t from, std::size_t to) {
    check(from, cells_.size());
    check(to, cells_.size());
    for (std::size_t at = from; at < to; ++at) swap_cells(at, at + 1);
    for (std::size_t at = from; at > to; --at) swap_cells(at, at - 1);
}

void CellStore::append_to(std::size_t i, const std::string& suffix) {
    check(i, cells_.size());
    set(i, cells_[i] + suffix);
}

void CellStore::assign(const std::vector<std::string>& values) {
    const std::vector<std::string> copy(values);
    clear();
    for (const std::string& v : copy) push_back(v);
}

std::size_t CellStore::find(const std::string& value) const {
    for (std::size_t i = 0; i < cells_.size(); ++i) {
        if (cells_[i] == value) return i;
    }
    return cells_.size();
}

std::string CellStore::join(const std::string& sep) const {
    std::string out;
    for (std::size_t i = 0; i < cells_.size(); ++i) {
        if (i > 0) out += sep;
        out += cells_[i];
    }
    return out;
}

void CellStore::clear() {
    while (!cells_.empty()) erase(cells_.size() - 1);
}

