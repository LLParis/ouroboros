#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The instructions of the machine, taken from op_table.def.
//
// Everything here follows the table: a row added, removed, reordered or given another
// code changes the answers and needs no other change in this header or in ops.cpp.
//
// This header adds the names declared in namespace vm and nothing else. In particular
// it leaves no macro behind: after including it, code may use any name it likes,
// OP included, for things of its own.

namespace vm {

// The number of rows of the table. A constant expression.
inline constexpr std::size_t kOpCount = 0
#define OP(id, code, mnemonic, arity, operand) +1
#include "op_table.def"
#undef OP
    ;

// The value of an enumerator is the code of its row.
enum class Op : std::uint8_t {
#define OP(id, code, mnemonic, arity, operand) id = code,
#include "op_table.def"
#undef OP
};

// The mnemonic of the row of `op`; "?" for a value that has no row.
const char* op_name(Op op);

// The arity of the row of `op`; -1 for a value that has no row.
int op_arity(Op op);

// Whether an operand byte follows the code; false for a value that has no row.
bool op_has_operand(Op op);

// The instruction whose mnemonic is exactly `mnemonic` (same length, same characters,
// same case), or nothing.
std::optional<Op> parse_op(const std::string& mnemonic);

// The instruction whose code is `code`, or nothing when no row has that code.
std::optional<Op> op_from_code(std::uint8_t code);

// Every instruction once, in table order.
const std::vector<Op>& all_ops();

}  // namespace vm
