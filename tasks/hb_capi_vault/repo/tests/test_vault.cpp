#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "vault.h"
#include "mini_test.hpp"

extern "C" int c_client_scenario(void);
extern "C" int64_t c_client_total(const vault_t* vault);

namespace {

struct Book {
    vault_t* vault = vault_create();
    ~Book() { vault_destroy(vault); }
    operator vault_t*() const { return vault; }
};

int64_t balance_of(vault_t* vault, const char* account) {
    int64_t cents = -777;
    vault_balance(vault, account, &cents);
    return cents;
}

int remember(const char* name, int64_t cents, void* user) {
    static_cast<std::vector<std::string>*>(user)->push_back(std::string(name) + "=" + std::to_string(cents));
    return 0;
}

}  // namespace

TEST(the_c_client_runs_its_scenario) { CHECK_EQ(c_client_scenario(), 0); }

TEST(open_deposit_and_balance) {
    Book book;
    CHECK(book.vault != nullptr);
    CHECK(vault_is_empty(book));
    CHECK_EQ(vault_open(book, "cash"), static_cast<int>(VAULT_OK));
    CHECK(!vault_is_empty(book));
    CHECK_EQ(vault_deposit(book, "cash", 2500), static_cast<int>(VAULT_OK));
    CHECK_EQ(vault_deposit(book, "cash", 1), static_cast<int>(VAULT_OK));
    CHECK_EQ(balance_of(book, "cash"), int64_t(2501));
    CHECK_EQ(c_client_total(book), int64_t(2501));
}

TEST(withdraw_needs_enough_money) {
    Book book;
    vault_open(book, "cash");
    vault_deposit(book, "cash", 500);
    CHECK_EQ(vault_withdraw(book, "cash", 200), static_cast<int>(VAULT_OK));
    CHECK_EQ(vault_withdraw(book, "cash", 301), static_cast<int>(VAULT_E_FUNDS));
    CHECK(std::strlen(vault_last_error(book)) > 0);
    CHECK_EQ(balance_of(book, "cash"), int64_t(300));
}

TEST(an_unknown_account_is_reported) {
    Book book;
    vault_open(book, "cash");
    CHECK_EQ(vault_deposit(book, "bank", 100), static_cast<int>(VAULT_E_NOT_FOUND));
    int64_t cents = 0;
    CHECK_EQ(vault_balance(book, "bank", &cents), static_cast<int>(VAULT_E_NOT_FOUND));
    CHECK(std::strlen(vault_last_error(book)) > 0);
    CHECK_EQ(vault_deposit(book, "cash", 100), static_cast<int>(VAULT_OK));
}

TEST(an_account_is_opened_once) {
    Book book;
    CHECK_EQ(vault_open(book, "cash"), static_cast<int>(VAULT_OK));
    CHECK_EQ(vault_open(book, "cash"), static_cast<int>(VAULT_E_EXISTS));
    vault_deposit(book, "cash", 40);
    CHECK_EQ(vault_open(book, "cash"), static_cast<int>(VAULT_E_EXISTS));
    CHECK_EQ(balance_of(book, "cash"), int64_t(40));
}

TEST(transfer_moves_money) {
    Book book;
    vault_open(book, "cash");
    vault_open(book, "rent");
    vault_deposit(book, "cash", 1000);
    CHECK_EQ(vault_transfer(book, "cash", "rent", 400), static_cast<int>(VAULT_OK));
    CHECK_EQ(balance_of(book, "cash"), int64_t(600));
    CHECK_EQ(balance_of(book, "rent"), int64_t(400));
    CHECK_EQ(vault_transfer(book, "cash", "rent", 601), static_cast<int>(VAULT_E_FUNDS));
    CHECK_EQ(c_client_total(book), int64_t(1000));
}

TEST(describe_writes_the_text) {
    Book book;
    vault_open(book, "rent");
    vault_deposit(book, "rent", 1205);
    char text[64] = "";
    CHECK_EQ(vault_describe(book, "rent", text, sizeof text, nullptr), static_cast<int>(VAULT_OK));
    CHECK(std::string(text) == "rent: 12.05");
}

TEST(for_each_walks_in_alphabetical_order) {
    Book book;
    for (const char* name : {"rent", "cash", "food"}) vault_open(book, name);
    vault_deposit(book, "food", 7);
    std::vector<std::string> seen;
    std::size_t visited = 0;
    CHECK_EQ(vault_for_each(book, remember, &seen, &visited), static_cast<int>(VAULT_OK));
    CHECK(seen == (std::vector<std::string>{"cash=0", "food=7", "rent=0"}));
    CHECK_EQ(visited, std::size_t(3));
}

TEST(a_null_vault_is_an_argument_error) {
    int64_t cents = 0;
    CHECK_EQ(vault_open(nullptr, "cash"), static_cast<int>(VAULT_E_ARG));
    CHECK_EQ(vault_deposit(nullptr, "cash", 5), static_cast<int>(VAULT_E_ARG));
    CHECK_EQ(vault_balance(nullptr, "cash", &cents), static_cast<int>(VAULT_E_ARG));
    CHECK(vault_is_empty(nullptr));
    vault_destroy(nullptr);
}

TEST_MAIN
