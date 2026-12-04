#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include "vault.h"
#include "mini_test.hpp"

extern "C" int strict_client_scenario(void);
extern "C" int c_client_scenario(void);

namespace {

const int kOk = VAULT_OK;
const int kArg = VAULT_E_ARG;
const int kNotFound = VAULT_E_NOT_FOUND;
const int kFunds = VAULT_E_FUNDS;
const int kRange = VAULT_E_RANGE;
const int kInternal = VAULT_E_INTERNAL;

struct Book {
    vault_t* vault = vault_create();
    Book() {
        for (const char* name : {"rent", "cash", "food", "taxes"}) vault_open(vault, name);
        vault_deposit(vault, "cash", 5000);
        vault_deposit(vault, "food", 250);
    }
    ~Book() { vault_destroy(vault); }
    operator vault_t*() const { return vault; }
};

int64_t balance_of(vault_t* vault, const char* account) {
    int64_t cents = -777;
    vault_balance(vault, account, &cents);
    return cents;
}

std::string error_of(const vault_t* vault) { return vault_last_error(vault); }

int stop_at_food(const char* name, int64_t, void* user) {
    static_cast<std::vector<std::string>*>(user)->push_back(name);
    return std::strcmp(name, "food") == 0 ? 1 : 0;
}

int throw_runtime_error(const char*, int64_t, void*) { throw std::runtime_error("callback failed"); }

int throw_a_number(const char*, int64_t, void*) { throw 42; }

}  // namespace

TEST(the_strict_c_client_runs_its_scenario) {
    CHECK_EQ(strict_client_scenario(), 0);
    CHECK_EQ(c_client_scenario(), 0);
}

TEST(success_clears_the_last_error) {
    Book book;
    CHECK(error_of(book).empty());
    CHECK_EQ(vault_deposit(book, "bank", 5), kNotFound);
    CHECK(!error_of(book).empty());
    CHECK(!error_of(book).empty());
    CHECK_EQ(vault_deposit(book, "cash", 5), kOk);
    CHECK(error_of(book).empty());
    CHECK_EQ(vault_withdraw(book, "food", 99999), kFunds);
    CHECK(!error_of(book).empty());
    int64_t cents = 0;
    CHECK_EQ(vault_balance(book, "food", &cents), kOk);
    CHECK(error_of(book).empty());
}

TEST(each_vault_has_its_own_last_error) {
    Book first;
    Book second;
    vault_deposit(first, "bank", 5);
    CHECK(!error_of(first).empty());
    CHECK(error_of(second).empty());
    CHECK(error_of(nullptr) == "no vault");
    vault_withdraw(second, "rent", 1);
    const std::string funds = error_of(second);
    vault_open(second, "rent");
    CHECK(!error_of(second).empty());
    CHECK(error_of(second) != funds);
}

TEST(null_strings_are_argument_errors) {
    Book book;
    int64_t cents = 0;
    char text[32];
    CHECK_EQ(vault_open(book, nullptr), kArg);
    CHECK_EQ(vault_deposit(book, nullptr, 5), kArg);
    CHECK_EQ(vault_withdraw(book, nullptr, 5), kArg);
    CHECK_EQ(vault_transfer(book, nullptr, "cash", 5), kArg);
    CHECK_EQ(vault_transfer(book, "cash", nullptr, 5), kArg);
    CHECK_EQ(vault_balance(book, nullptr, &cents), kArg);
    CHECK_EQ(vault_describe(book, nullptr, text, sizeof text, nullptr), kArg);
    CHECK(!error_of(book).empty());
    CHECK_EQ(balance_of(book, "cash"), int64_t(5000));
}

TEST(null_outputs_and_callbacks_are_argument_errors) {
    Book book;
    std::size_t visited = 77;
    CHECK_EQ(vault_balance(book, "cash", nullptr), kArg);
    CHECK_EQ(vault_for_each(book, nullptr, nullptr, &visited), kArg);
    CHECK_EQ(visited, std::size_t(77));
    CHECK_EQ(vault_describe(book, "cash", nullptr, 16, nullptr), kArg);
    CHECK_EQ(vault_for_each(nullptr, stop_at_food, nullptr, &visited), kArg);
    CHECK_EQ(vault_describe(nullptr, "cash", nullptr, 0, nullptr), kArg);
    CHECK_EQ(vault_transfer(nullptr, "cash", "rent", 1), kArg);
}

TEST(values_the_vault_rejects_are_argument_errors) {
    Book book;
    CHECK_EQ(vault_deposit(book, "cash", 0), kArg);
    CHECK_EQ(vault_deposit(book, "cash", -5), kArg);
    CHECK_EQ(vault_withdraw(book, "cash", -1), kArg);
    CHECK_EQ(vault_open(book, ""), kArg);
    CHECK_EQ(vault_open(book, "Has Capitals"), kArg);
    CHECK_EQ(vault_open(book, std::string(33, 'a').c_str()), kArg);
    CHECK_EQ(vault_open(book, std::string(32, 'a').c_str()), kOk);
    CHECK_EQ(balance_of(book, "cash"), int64_t(5000));
}

TEST(describe_fills_what_fits_and_reports_the_length) {
    Book book;
    char small[6];
    std::memset(small, '#', sizeof small);
    std::size_t needed = 0;
    CHECK_EQ(vault_describe(book, "cash", small, sizeof small, &needed), kRange);
    CHECK(std::string(small) == "cash:");
    CHECK_EQ(needed, std::strlen("cash: 50.00"));
    char exact[12];
    needed = 0;
    CHECK_EQ(vault_describe(book, "cash", exact, sizeof exact, &needed), kOk);
    CHECK(std::string(exact) == "cash: 50.00");
    CHECK_EQ(needed, std::size_t(11));
    char one_short[11];
    CHECK_EQ(vault_describe(book, "cash", one_short, sizeof one_short, nullptr), kRange);
    CHECK(std::string(one_short) == "cash: 50.0");
    char single[1] = {'#'};
    CHECK_EQ(vault_describe(book, "cash", single, 1, nullptr), kRange);
    CHECK_EQ(single[0], '\0');
}

TEST(describe_with_size_zero_asks_for_the_length) {
    Book book;
    std::size_t needed = 0;
    CHECK_EQ(vault_describe(book, "food", nullptr, 0, &needed), kRange);
    CHECK_EQ(needed, std::strlen("food: 2.50"));
    char untouched[4] = {'a', 'b', 'c', 'd'};
    needed = 0;
    CHECK_EQ(vault_describe(book, "food", untouched, 0, &needed), kRange);
    CHECK_EQ(untouched[0], 'a');
    CHECK_EQ(needed, std::size_t(10));
    needed = 55;
    CHECK_EQ(vault_describe(book, "bank", nullptr, 0, &needed), kNotFound);
    CHECK_EQ(needed, std::size_t(55));
}

TEST(for_each_stops_when_the_callback_says_so) {
    Book book;
    std::vector<std::string> seen;
    std::size_t visited = 0;
    CHECK_EQ(vault_for_each(book, stop_at_food, &seen, &visited), kOk);
    CHECK(seen == (std::vector<std::string>{"cash", "food"}));
    CHECK_EQ(visited, std::size_t(2));
    CHECK(error_of(book).empty());
}

TEST(a_failing_callback_stays_inside) {
    Book book;
    std::size_t visited = 31;
    CHECK_EQ(vault_for_each(book, throw_runtime_error, nullptr, &visited), kInternal);
    CHECK_EQ(visited, std::size_t(31));
    CHECK(!error_of(book).empty());
    CHECK_EQ(vault_for_each(book, throw_a_number, nullptr, nullptr), kInternal);
    CHECK(!error_of(book).empty());
    CHECK_EQ(vault_deposit(book, "cash", 1), kOk);
    CHECK_EQ(balance_of(book, "cash"), int64_t(5001));
}

TEST(a_failed_transfer_changes_nothing) {
    Book book;
    CHECK_EQ(vault_transfer(book, "cash", "bank", 100), kNotFound);
    CHECK_EQ(balance_of(book, "cash"), int64_t(5000));
    CHECK_EQ(vault_transfer(book, "cash", "Bad Name", 100), kArg);
    CHECK_EQ(balance_of(book, "cash"), int64_t(5000));
    CHECK_EQ(vault_transfer(book, "food", "cash", 251), kFunds);
    CHECK_EQ(balance_of(book, "food"), int64_t(250));
    CHECK_EQ(balance_of(book, "cash"), int64_t(5000));
    CHECK_EQ(vault_transfer(book, "food", "cash", 250), kOk);
    CHECK_EQ(balance_of(book, "cash"), int64_t(5250));
}

TEST(a_transfer_needs_two_accounts) {
    Book book;
    CHECK_EQ(vault_transfer(book, "cash", "cash", 100), kArg);
    CHECK_EQ(balance_of(book, "cash"), int64_t(5000));
    CHECK_EQ(vault_transfer(book, "cash", "rent", 0), kArg);
    CHECK_EQ(balance_of(book, "rent"), int64_t(0));
}

TEST(outputs_are_written_only_on_success) {
    Book book;
    int64_t cents = 4242;
    CHECK_EQ(vault_balance(book, "bank", &cents), kNotFound);
    CHECK_EQ(cents, int64_t(4242));
    CHECK_EQ(vault_balance(book, "Bad Name", &cents), kArg);
    CHECK_EQ(cents, int64_t(4242));
    CHECK_EQ(vault_balance(nullptr, "cash", &cents), kArg);
    CHECK_EQ(cents, int64_t(4242));
    CHECK_EQ(vault_balance(book, "food", &cents), kOk);
    CHECK_EQ(cents, int64_t(250));
}

TEST_MAIN
