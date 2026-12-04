/* A second C program, built with warnings as errors. */
#include "vault.h"
#include "vault.h"

#include <string.h>

static int stop_at_second(const char* name, int64_t cents, void* user) {
    int* calls = (int*)user;
    (void)name;
    (void)cents;
    *calls += 1;
    return *calls == 2 ? 5 : 0;
}

/* 0 when everything went as the header promises, else the failing step. */
int strict_client_scenario(void) {
    char small[8];
    char big[64];
    size_t needed = 999;
    size_t visited = 999;
    int64_t cents = -42;
    int calls = 0;
    vault_t* vault = vault_create();
    if (vault == NULL) return 1;
    if (vault_open(vault, "savings") != VAULT_OK) return 2;
    if (vault_open(vault, "cash") != VAULT_OK) return 3;
    if (vault_open(vault, "taxes") != VAULT_OK) return 4;
    if (vault_deposit(vault, "savings", 123456) != VAULT_OK) return 5;
    if (vault_describe(vault, "savings", NULL, 0, &needed) != VAULT_E_RANGE) return 6;
    if (needed != strlen("savings: 1234.56")) return 7;
    memset(small, 'x', sizeof small);
    if (vault_describe(vault, "savings", small, sizeof small, &needed) != VAULT_E_RANGE) return 8;
    if (strcmp(small, "savings") != 0) return 9;
    if (vault_describe(vault, "savings", big, sizeof big, &needed) != VAULT_OK) return 10;
    if (strcmp(big, "savings: 1234.56") != 0 || needed != 16) return 11;
    if (strcmp(vault_last_error(vault), "") != 0) return 12;
    if (vault_for_each(vault, stop_at_second, &calls, &visited) != VAULT_OK) return 13;
    if (calls != 2 || visited != 2) return 14;
    if (vault_balance(vault, "nobody", &cents) != VAULT_E_NOT_FOUND || cents != -42) return 15;
    if (strlen(vault_last_error(vault)) == 0) return 16;
    if (vault_transfer(vault, "savings", "nobody", 100) != VAULT_E_NOT_FOUND) return 17;
    if (vault_balance(vault, "savings", &cents) != VAULT_OK || cents != 123456) return 18;
    if (vault_open(vault, NULL) != VAULT_E_ARG) return 19;
    if (vault_is_empty(vault)) return 20;
    vault_destroy(vault);
    vault_destroy(NULL);
    return 0;
}
