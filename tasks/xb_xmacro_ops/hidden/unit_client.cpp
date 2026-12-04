#include "ops.hpp"
#include "vm.hpp"
#include "tools.hpp"

#include <array>

// Client code with names of its own.
namespace client {

int OP(int value) { return value + 1; }

struct Table {
    int OP(int id, int code, int mnemonic, int arity, int operand) const {
        return id + code + mnemonic + arity + operand;
    }
};

const std::array<int, vm::kOpCount> kSlots = {};

}  // namespace client

int client_value() {
    return client::OP(40) + client::Table{}.OP(1, 2, 3, 4, 5) + static_cast<int>(client::kSlots.size());
}
