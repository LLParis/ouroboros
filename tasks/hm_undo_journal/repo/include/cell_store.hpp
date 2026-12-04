#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "journal.hpp"

// A list of text cells whose changes can be rolled back.
//
// Contract.
//  C1 Undo. Between begin() and the matching rollback() or commit(), every
//     change made through any member below is recorded, so that rollback()
//     brings the cells back to exactly what they were at begin(): same
//     number of cells, same contents, same order.
//  C2 No transaction, no records. While no savepoint is open, changes are
//     applied and nothing is recorded.
//  C3 Strong guarantee. If recording a change throws (see Journal rule J4),
//     the call that wanted to make the change has no effect on the cells.
//     clear(), move_cell() and assign() are the exceptions: they work in
//     steps of one cell, and the steps done before the throw stay done (and
//     can still be rolled back).
//  C4 Aliasing. A value argument may refer to a cell of this store, the cell
//     being written included; the value stored is the one the argument had
//     before the call.
//  C5 Indexes. get, set, erase and swap_cells need indexes below size();
//     insert accepts index == size() as well. Otherwise they throw
//     std::out_of_range and change nothing.
class CellStore {
public:
    explicit CellStore(std::size_t max_undo_records = SIZE_MAX) : journal_(max_undo_records) {}

    std::size_t size() const { return cells_.size(); }
    const std::string& get(std::size_t i) const;
    const std::vector<std::string>& cells() const { return cells_; }

    void set(std::size_t i, const std::string& value);
    void insert(std::size_t i, const std::string& value);
    void push_back(const std::string& value) { insert(cells_.size(), value); }
    void erase(std::size_t i);
    void swap_cells(std::size_t i, std::size_t j);
    void clear();

    // Takes the cell at `from` out and puts it back so that it ends up at
    // index `to`; the cells between shift by one. Both must be below size().
    void move_cell(std::size_t from, std::size_t to);

    // Adds suffix to the end of cell i.
    void append_to(std::size_t i, const std::string& suffix);

    // Replaces all cells by the given ones.
    void assign(const std::vector<std::string>& values);

    // Index of the first cell equal to value, or size() when there is none.
    std::size_t find(const std::string& value) const;

    // All cells joined with sep between neighbours.
    std::string join(const std::string& sep) const;

    Savepoint begin() { return journal_.open(); }
    void rollback(Savepoint sp) { journal_.rollback_to(sp, cells_); }
    void commit(Savepoint sp) { journal_.commit(sp); }
    const Journal& journal() const { return journal_; }

private:
    void check(std::size_t i, std::size_t limit) const;
    UndoRecord set_record(std::size_t i);

    std::vector<std::string> cells_;
    Journal journal_;
};

