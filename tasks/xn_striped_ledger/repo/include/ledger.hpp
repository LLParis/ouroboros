#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

// Accounts with non-negative integer balances, stored in a StripedMap.
//
// Thread safety, for ALL member functions: any number of threads may call
// any mix of them at the same time, with any accounts in any order, without
// data races, lock-order inversions or deadlocks. No balance is ever
// negative and transfers neither create nor destroy money. How the state is
// represented is private to src/ledger.cpp (see Impl) and may be changed
// freely.
class Ledger {
public:
    // Throws std::invalid_argument if stripes == 0.
    explicit Ledger(std::size_t stripes);
    ~Ledger();
    Ledger(const Ledger&) = delete;
    Ledger& operator=(const Ledger&) = delete;

    // Opens an account. Returns false, changing nothing, if the account
    // already exists. Throws std::invalid_argument if balance < 0.
    bool open(std::int64_t account, std::int64_t balance);

    // The balance of an account, or nothing if it does not exist.
    std::optional<std::int64_t> balance(std::int64_t account) const;

    // Moves `amount` from one account to another as one atomic step and
    // returns true. Returns false and changes no balance when
    //   - either account does not exist,
    //   - from == to, or
    //   - the balance of `from` is smaller than `amount`.
    // Throws std::invalid_argument if amount <= 0 (that call is not counted
    // in the statistics below).
    bool transfer(std::int64_t from, std::int64_t to, std::int64_t amount);

    // The sum of all balances at one instant (never a state in which a
    // transfer has left one account but not yet reached the other).
    std::int64_t total() const;

    // How many transfer() calls have returned true and false so far. Every
    // call that returns is counted exactly once, also when many threads
    // transfer at the same time between unrelated accounts.
    struct Stats {
        std::uint64_t completed = 0;  // returned true
        std::uint64_t rejected = 0;   // returned false
    };
    Stats stats() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

