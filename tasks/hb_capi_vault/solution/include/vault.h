#ifndef VAULT_H
#define VAULT_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* --------------------------------------------------------------------------
 * The C interface of the vault
 *
 *  C1  This header is read by C11 and by C++ translation units, and both
 *      kinds link against the one library built from src/. It may be
 *      included any number of times.
 *  C2  No exception ever leaves a function of this interface, whatever the
 *      library or a callback does. Every failure is reported through the
 *      result code:
 *        VAULT_E_ARG        a null pointer where one is not allowed, or a
 *                            value the vault rejects as invalid
 *        VAULT_E_NOT_FOUND  an account that does not exist
 *        VAULT_E_EXISTS     an account that exists already
 *        VAULT_E_FUNDS      not enough money in the account
 *        VAULT_E_RANGE      a buffer too small for the whole text
 *        VAULT_E_INTERNAL   every other failure, a failing callback included
 *  C3  vault_last_error describes the outcome of the latest call made on
 *      that vault: a text that is not empty after a call that failed, and
 *      the empty string after a call that returned VAULT_OK. Calls to
 *      vault_last_error itself do not count. It never returns NULL; for a
 *      NULL vault it returns "no vault".
 *  C4  A NULL vault makes every function return VAULT_E_ARG, and
 *      vault_destroy(NULL) do nothing. A NULL account name or a NULL
 *      callback is VAULT_E_ARG too, and so is a NULL output pointer unless
 *      its description says it may be NULL.
 *  C5  Output parameters are written by calls that return VAULT_OK and are
 *      left exactly as they were by calls that fail. vault_describe is the
 *      one exception, described at its declaration.
 *  C6  vault_transfer happens completely or not at all: after a transfer
 *      that failed, both balances are what they were before the call. The
 *      two accounts must be different ones (VAULT_E_ARG).
 *  C7  vault_for_each calls the callback once per account in alphabetical
 *      order of the names, until the accounts run out or the callback
 *      returns a value other than 0, which ends the walk early. Ending
 *      early is not a failure.
 *  C8  Amounts are whole cents. What counts as a valid account name or
 *      amount is decided by the class in src/vault_core.hpp.
 * ------------------------------------------------------------------------ */

#ifdef __cplusplus
extern "C" {
#endif

enum {
    VAULT_OK = 0,
    VAULT_E_ARG = 1,
    VAULT_E_NOT_FOUND = 2,
    VAULT_E_EXISTS = 3,
    VAULT_E_FUNDS = 4,
    VAULT_E_RANGE = 5,
    VAULT_E_INTERNAL = 6
};

typedef struct vault vault_t;

/* Called with the name and balance of one account. */
typedef int (*vault_visit_fn)(const char* name, int64_t cents, void* user);

/* A new, empty vault, or NULL when none could be made. */
vault_t* vault_create(void);
void vault_destroy(vault_t* vault);

int vault_open(vault_t* vault, const char* account);
int vault_deposit(vault_t* vault, const char* account, int64_t cents);
int vault_withdraw(vault_t* vault, const char* account, int64_t cents);
int vault_transfer(vault_t* vault, const char* from, const char* to, int64_t cents);

/* The balance of the account goes to *cents. */
int vault_balance(const vault_t* vault, const char* account, int64_t* cents);

/* True when the vault has no accounts, and for a NULL vault. */
bool vault_is_empty(const vault_t* vault);

/* Writes the one-line description of the account as a C string.
 *
 * When `needed` is not NULL it receives the length of the whole text, not
 * counting the terminating NUL. When `size` is not 0, the buffer receives as
 * much of the start of the text as fits and is always NUL-terminated. Both
 * happen whether or not the whole text fits. The result is VAULT_OK when it
 * does and VAULT_E_RANGE when it does not. A size of 0 is allowed, and with
 * it a NULL buffer: that is how a caller asks for the length. */
int vault_describe(const vault_t* vault, const char* account, char* buffer, size_t size, size_t* needed);

/* Walks the accounts (C7). When `visited` is not NULL it receives the number
 * of calls made to the callback. */
int vault_for_each(const vault_t* vault, vault_visit_fn visit, void* user, size_t* visited);

const char* vault_last_error(const vault_t* vault);

#ifdef __cplusplus
}
#endif

#endif
