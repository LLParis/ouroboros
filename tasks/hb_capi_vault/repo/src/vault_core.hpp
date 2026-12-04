#pragma once
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

class AccountExists : public std::logic_error {
public:
    using std::logic_error::logic_error;
};

class InsufficientFunds : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Accounts with balances in whole cents.
//
//   - An account name is 1 to 32 characters, each a lower-case letter, a
//     digit or '_'. Any other name is std::invalid_argument, wherever a name
//     is taken.
//   - Naming an account that does not exist is std::out_of_range, except in
//     open(), where the account must not exist yet (AccountExists).
//   - An amount must be greater than 0 (std::invalid_argument).
//   - withdraw and transfer throw InsufficientFunds when the account holds
//     less than the amount.
//   - transfer needs two different accounts (std::invalid_argument) and
//     changes either both balances or neither.
class Vault {
public:
    void open(const std::string& name);
    void deposit(const std::string& name, std::int64_t cents);
    void withdraw(const std::string& name, std::int64_t cents);
    void transfer(const std::string& from, const std::string& to, std::int64_t cents);

    std::int64_t balance(const std::string& name) const;
    bool empty() const { return accounts_.empty(); }

    // Every account name, in alphabetical order.
    std::vector<std::string> names() const;

    // "<name>: <units>.<two digits of cents>", as in "rent: 12.05".
    std::string describe(const std::string& name) const;

private:
    std::int64_t& entry(const std::string& name);
    std::map<std::string, std::int64_t> accounts_;
};
