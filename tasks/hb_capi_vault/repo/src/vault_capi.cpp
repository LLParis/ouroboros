#include "vault.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <string>

#include "vault_core.hpp"

struct vault {
    Vault core;
    mutable std::string error;
};

namespace {

int fail(const vault* handle, int code, const std::string& message) {
    handle->error = message;
    return code;
}

// A required name as a string.
std::string name_of(const char* text) {
    return std::string(text);
}

// Runs the body of one API call and turns its outcome into a result code.
template <typename Body>
int guarded(const vault* handle, Body body) {
    if (handle == nullptr) return VAULT_E_ARG;
    try {
        const int code = body();
        return code;
    } catch (const AccountExists& error) {
        return fail(handle, VAULT_E_EXISTS, error.what());
    } catch (const InsufficientFunds& error) {
        return fail(handle, VAULT_E_FUNDS, error.what());
    }
}

}  // namespace

vault_t* vault_create(void) { return new (std::nothrow) vault(); }

void vault_destroy(vault_t* handle) { delete handle; }

int vault_open(vault_t* handle, const char* account) {
    return guarded(handle, [&] {
        handle->core.open(name_of(account));
        return static_cast<int>(VAULT_OK);
    });
}

int vault_deposit(vault_t* handle, const char* account, int64_t cents) {
    return guarded(handle, [&] {
        handle->core.deposit(name_of(account), cents);
        return static_cast<int>(VAULT_OK);
    });
}

int vault_withdraw(vault_t* handle, const char* account, int64_t cents) {
    return guarded(handle, [&] {
        handle->core.withdraw(name_of(account), cents);
        return static_cast<int>(VAULT_OK);
    });
}

int vault_transfer(vault_t* handle, const char* from, const char* to, int64_t cents) {
    return guarded(handle, [&] {
        handle->core.withdraw(name_of(from), cents);
        handle->core.deposit(name_of(to), cents);
        return static_cast<int>(VAULT_OK);
    });
}

int vault_balance(const vault_t* handle, const char* account, int64_t* cents) {
    return guarded(handle, [&] {
        if (cents == nullptr) return fail(handle, VAULT_E_ARG, "the output pointer is NULL");
        *cents = 0;
        *cents = handle->core.balance(name_of(account));
        return static_cast<int>(VAULT_OK);
    });
}

bool vault_is_empty(const vault_t* handle) { return handle == nullptr || handle->core.empty(); }

int vault_describe(const vault_t* handle, const char* account, char* buffer, size_t size, size_t* needed) {
    return guarded(handle, [&] {
        if (buffer == nullptr && size != 0) return fail(handle, VAULT_E_ARG, "the buffer is NULL");
        const std::string text = handle->core.describe(name_of(account));
        if (needed != nullptr) *needed = text.size() + 1;
        if (text.size() >= size) return fail(handle, VAULT_E_RANGE, "the buffer is too small for the text");
        std::memcpy(buffer, text.c_str(), text.size() + 1);
        return static_cast<int>(VAULT_OK);
    });
}

int vault_for_each(const vault_t* handle, vault_visit_fn visit, void* user, size_t* visited) {
    return guarded(handle, [&] {
        if (visit == nullptr) return fail(handle, VAULT_E_ARG, "the callback is NULL");
        size_t calls = 0;
        for (const std::string& name : handle->core.names()) {
            ++calls;
            visit(name.c_str(), handle->core.balance(name), user);
        }
        if (visited != nullptr) *visited = calls;
        return static_cast<int>(VAULT_OK);
    });
}

const char* vault_last_error(const vault_t* handle) {
    if (handle == nullptr) return "no vault";
    return handle->error.c_str();
}
