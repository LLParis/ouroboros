#pragma once
#include "cell_store.hpp"

// A scope guard for one savepoint of a CellStore.
//
// Contract.
//  G1 Construction opens a savepoint. commit() and rollback() finish the
//     transaction through the store; a transaction that is still active when
//     it is destroyed rolls back. Each transaction finishes at most once: no
//     savepoint is ever committed or rolled back twice by its guard.
//  G2 active() is true from construction until commit(), rollback() or
//     being moved from. commit() and rollback() on a transaction that is not
//     active throw std::logic_error and do nothing else.
//  G3 A transaction made by moving takes over the savepoint; the moved-from
//     object is no longer active and its destructor does nothing.
//  G4 Transactions on the same store finish innermost first. If an outer one
//     finishes while an inner one is still active, the inner savepoint is
//     closed with it (Journal rules J1 and J2); the inner guard's commit()
//     and rollback() then throw std::logic_error, and its destructor does
//     nothing and does not throw.
class Transaction {
public:
    explicit Transaction(CellStore& store);
    Transaction(Transaction&& other) noexcept;
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;
    Transaction& operator=(Transaction&&) = delete;
    ~Transaction();

    void commit();
    void rollback();
    bool active() const { return active_; }

private:
    CellStore* store_;
    Savepoint sp_;
    bool active_;
};

