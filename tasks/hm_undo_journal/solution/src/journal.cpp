#include "journal.hpp"

#include <stdexcept>
#include <utility>

Savepoint Journal::open() {
    marks_.push_back(Mark{records_.size(), next_serial_});
    return Savepoint{marks_.size(), next_serial_++};
}

bool Journal::log(UndoRecord record) {
    if (marks_.empty()) return false;
    if (records_.size() >= max_records_) throw std::length_error("Journal: record limit reached");
    records_.push_back(std::move(record));
    return true;
}

std::size_t Journal::locate(Savepoint sp) const {
    if (sp.depth == 0 || sp.depth > marks_.size() || marks_[sp.depth - 1].serial != sp.serial) {
        throw std::logic_error("Journal: savepoint is not open");
    }
    return sp.depth - 1;
}

void Journal::rollback_to(Savepoint sp, std::vector<std::string>& cells) {
    const std::size_t at = locate(sp);
    const std::size_t first = marks_[at].first_record;
    for (std::size_t i = records_.size(); i-- > first;) {
        UndoRecord& r = records_[i];
        const auto where = cells.begin() + static_cast<std::ptrdiff_t>(r.index);
        switch (r.kind) {
            case UndoKind::Set:
                cells[r.index] = std::move(r.value);
                break;
            case UndoKind::Insert:
                cells.erase(where);
                break;
            case UndoKind::Erase:
                cells.insert(where, std::move(r.value));
                break;
            case UndoKind::Swap:
                std::swap(cells[r.index], cells[r.other]);
                break;
        }
    }
    records_.erase(records_.begin() + static_cast<std::ptrdiff_t>(first), records_.end());
    marks_.erase(marks_.begin() + static_cast<std::ptrdiff_t>(at), marks_.end());
}

void Journal::commit(Savepoint sp) {
    const std::size_t at = locate(sp);
    if (at == 0) records_.clear();
    marks_.erase(marks_.begin() + static_cast<std::ptrdiff_t>(at), marks_.end());
}

