/* A C program that uses the vault through its C interface. */
#include "vault.h"

#include <string.h>

#include "vault.h"

static int add_up(const char* name, int64_t cents, void* user) {
    int64_t* sum = (int64_t*)user;
    (void)name;
    *sum += cents;
    return 0;
}

/* Returns 0 when every step went as include/vault.h promises, and otherwise
 * the number of the first step that did not. */
int c_client_scenario(void) {
    char text[64];
    int64_t cents = -1;
    int64_t sum = 0;
    size_t visited = 0;
    vault_t* vault = vault_create();
    if (vault == NULL) return 1;
    if (!vault_is_empty(vault)) return 2;
    if (vault_open(vault, "cash") != VAULT_OK) return 3;
    if (vault_open(vault, "rent") != VAULT_OK) return 4;
    if (vault_deposit(vault, "cash", 150000) != VAULT_OK) return 5;
    if (vault_transfer(vault, "cash", "rent", 120500) != VAULT_OK) return 6;
    if (vault_balance(vault, "cash", &cents) != VAULT_OK || cents != 29500) return 7;
    if (vault_withdraw(vault, "cash", 30000) != VAULT_E_FUNDS) return 8;
    if (vault_describe(vault, "rent", text, sizeof text, NULL) != VAULT_OK) return 9;
    if (strcmp(text, "rent: 1205.00") != 0) return 10;
    if (vault_for_each(vault, add_up, &sum, &visited) != VAULT_OK) return 11;
    if (sum != 150000 || visited != 2) return 12;
    if (vault_is_empty(vault)) return 13;
    vault_destroy(vault);
    return 0;
}

/* The sum of all balances, or -1 when the walk failed. */
int64_t c_client_total(const vault_t* vault) {
    int64_t sum = 0;
    if (vault_for_each(vault, add_up, &sum, NULL) != VAULT_OK) return -1;
    return sum;
}
