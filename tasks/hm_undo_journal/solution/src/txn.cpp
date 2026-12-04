#include "txn.hpp"

#include <stdexcept>

Transaction::Transaction(CellStore& store) : store_(&store), sp_(store.begin()), active_(true) {}

Transaction::Transaction(Transaction&& other) noexcept
    : store_(other.store_), sp_(other.sp_), active_(other.active_) {
    other.active_ = false;
}

Transaction::~Transaction() {
    if (!active_) return;
    try {
        store_->rollback(sp_);
    } catch (const std::logic_error&) {
        // The savepoint was closed by an outer transaction.
    }
}

void Transaction::commit() {
    if (!active_) throw std::logic_error("Transaction::commit: not active");
    active_ = false;
    store_->commit(sp_);
}

void Transaction::rollback() {
    if (!active_) throw std::logic_error("Transaction::rollback: not active");
    active_ = false;
    store_->rollback(sp_);
}

