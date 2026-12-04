#include "ledger.hpp"

#include <atomic>
#include <stdexcept>

#include "striped_map.hpp"

struct Ledger::Impl {
    StripedMap accounts;
    std::atomic<std::uint64_t> completed{0};
    std::atomic<std::uint64_t> rejected{0};

    explicit Impl(std::size_t stripes) : accounts(stripes) {}
};

Ledger::Ledger(std::size_t stripes) : impl_(std::make_unique<Impl>(stripes)) {}

Ledger::~Ledger() = default;

bool Ledger::open(std::int64_t account, std::int64_t balance) {
    if (balance < 0) throw std::invalid_argument("Ledger: negative opening balance");
    // An existing account must keep its balance, so look before inserting.
    if (impl_->accounts.get(account).has_value()) return false;
    return impl_->accounts.insert(account, balance);
}

std::optional<std::int64_t> Ledger::balance(std::int64_t account) const { return impl_->accounts.get(account); }

bool Ledger::transfer(std::int64_t from, std::int64_t to, std::int64_t amount) {
    if (amount <= 0) throw std::invalid_argument("Ledger: amount must be positive");
    if (from == to) {
        ++impl_->rejected;
        return false;
    }
    bool moved = false;
    const bool found = impl_->accounts.visit_pair(from, to, [&](std::int64_t& source, std::int64_t& target) {
        if (source < amount) {
            ++impl_->rejected;
            return;
        }
        source -= amount;
        target += amount;
        moved = true;
        ++impl_->completed;
    });
    if (!found) ++impl_->rejected;
    return moved;
}

std::int64_t Ledger::total() const {
    std::int64_t sum = 0;
    for (const auto& entry : impl_->accounts.snapshot()) sum += entry.second;
    return sum;
}

Ledger::Stats Ledger::stats() const {
    Stats s;
    s.completed = impl_->completed;
    s.rejected = impl_->rejected;
    return s;
}
