#include "vault_core.hpp"

namespace {

void require_name(const std::string& name) {
    bool valid = !name.empty() && name.size() <= 32;
    for (char c : name) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) valid = false;
    }
    if (!valid) throw std::invalid_argument("'" + name + "' is not a valid account name");
}

void require_amount(std::int64_t cents) {
    if (cents <= 0) throw std::invalid_argument("an amount must be greater than 0");
}

}  // namespace

std::int64_t& Vault::entry(const std::string& name) {
    require_name(name);
    const auto found = accounts_.find(name);
    if (found == accounts_.end()) throw std::out_of_range("there is no account '" + name + "'");
    return found->second;
}

void Vault::open(const std::string& name) {
    require_name(name);
    if (accounts_.count(name) != 0) throw AccountExists("account '" + name + "' exists already");
    accounts_[name] = 0;
}

void Vault::deposit(const std::string& name, std::int64_t cents) {
    std::int64_t& balance = entry(name);
    require_amount(cents);
    balance += cents;
}

void Vault::withdraw(const std::string& name, std::int64_t cents) {
    std::int64_t& balance = entry(name);
    require_amount(cents);
    if (balance < cents) throw InsufficientFunds("account '" + name + "' does not hold that much");
    balance -= cents;
}

void Vault::transfer(const std::string& from, const std::string& to, std::int64_t cents) {
    std::int64_t& source = entry(from);
    std::int64_t& target = entry(to);
    if (&source == &target) throw std::invalid_argument("a transfer needs two different accounts");
    require_amount(cents);
    if (source < cents) throw InsufficientFunds("account '" + from + "' does not hold that much");
    source -= cents;
    target += cents;
}

std::int64_t Vault::balance(const std::string& name) const { return const_cast<Vault*>(this)->entry(name); }

std::vector<std::string> Vault::names() const {
    std::vector<std::string> out;
    for (const auto& [name, cents] : accounts_) out.push_back(name);
    return out;
}

std::string Vault::describe(const std::string& name) const {
    const std::int64_t cents = balance(name);
    const std::string rest = std::to_string(cents % 100);
    return name + ": " + std::to_string(cents / 100) + "." + (rest.size() < 2 ? "0" + rest : rest);
}
