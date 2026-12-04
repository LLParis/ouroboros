#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Names one open savepoint of a Journal. A default-constructed Savepoint
// names nothing.
struct Savepoint {
    std::size_t depth = 0;
    std::uint64_t serial = 0;
};

// What the recorded change did to the cells.
enum class UndoKind { Set, Insert, Erase, Swap };

// Everything needed to undo one change to a vector of cells.
//   Set:    cell `index` was overwritten; `value` is what it held before.
//   Insert: a cell was inserted at `index`.
//   Erase:  the cell at `index` was removed; `value` is what it held.
//   Swap:   the cells `index` and `other` exchanged their contents.
struct UndoRecord {
    UndoKind kind;
    std::size_t index;
    std::string value;
    std::size_t other = 0;
    std::string* cell = nullptr;  // for Set: the cell to restore
};

// The undo log of a cell vector.
//
// Savepoints nest: each one is opened inside the ones that are already open,
// and depth() is how many are open. A record always belongs to the innermost
// savepoint that is open when it is logged.
//
// Contract.
//  J1 Rolling back. rollback_to(sp, cells) undoes every change recorded since
//     sp was opened, the newest first, so that cells is again exactly what it
//     was when sp was opened, however the cells were moved, added or removed
//     in between. Those records are then gone: nothing is ever undone twice,
//     and records() no longer counts them. sp and every savepoint opened
//     after it are closed.
//  J2 Committing. commit(sp) closes sp and every savepoint opened after it.
//     While another savepoint remains open, the records stay and now belong
//     to it, so rolling that one back still undoes them. When no savepoint
//     remains open, all records are discarded.
//  J3 Validity. A Savepoint value is accepted only while the savepoint it
//     was returned for is still open. Any other value (default-constructed,
//     already closed, or closed and followed by a new savepoint at the same
//     depth) makes rollback_to() and commit() throw std::logic_error and
//     change nothing.
//  J4 Logging. log() stores the record and returns true while a savepoint is
//     open, and returns false, storing nothing, otherwise. When records()
//     has reached the limit given to the constructor it throws
//     std::length_error and changes nothing.
class Journal {
public:
    explicit Journal(std::size_t max_records = SIZE_MAX) : max_records_(max_records) {}

    Savepoint open();
    std::size_t depth() const { return marks_.size(); }
    std::size_t records() const { return records_.size(); }

    bool log(UndoRecord record);
    void rollback_to(Savepoint sp, std::vector<std::string>& cells);
    void commit(Savepoint sp);

private:
    struct Mark {
        std::size_t first_record;
        std::uint64_t serial;
    };
    // Position of sp among the open savepoints; throws when it is not open.
    std::size_t locate(Savepoint sp) const;

    std::vector<UndoRecord> records_;
    std::vector<Mark> marks_;
    std::uint64_t next_serial_ = 1;
    std::size_t max_records_;
};

