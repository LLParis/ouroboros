#pragma once
#include <string_view>

enum class Op {
#define OP(name, text, operands) name,
#include "opcodes.def"
#undef OP
};

// How many instructions include/opcodes.def lists.
inline constexpr int op_count = 0
#define OP(name, text, operands) +1
#include "opcodes.def"
#undef OP
    ;

struct OpInfo {
    Op op;
    const char* mnemonic;
    int operands;
};

// The line of include/opcodes.def that describes `op`.
const OpInfo& info(Op op);

// The instruction with this mnemonic, or nullptr when there is none.
// Mnemonics are matched without regard to case: "jz", "JZ" and "Jz" all name
// the same instruction.
const OpInfo* find_op(std::string_view mnemonic);
