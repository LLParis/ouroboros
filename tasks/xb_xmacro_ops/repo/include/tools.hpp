#pragma once
#include <string>

#include "vm.hpp"

namespace vm {

// Turns assembly text into a program. One instruction per line: the mnemonic, and a
// decimal number from -128 to 127 after it exactly when the instruction has an operand.
// Text after ';' and blank lines are ignored. On a mistake returns false, leaves
// `program` alone and sets `error` to "line <n>: <what>".
bool assemble(const std::string& source, Program& program, std::string& error);

// One line per instruction: "<offset>: <mnemonic>" or "<offset>: <mnemonic> <operand>".
// A byte that is no instruction is listed as "<offset>: .byte <value>", and an
// instruction whose operand is missing as "<offset>: <mnemonic> ?".
std::string disassemble(const Program& program);

// Runs the program and returns "<offset>:<mnemonic>" for every instruction carried out,
// separated by spaces.
std::string trace(const Program& program, std::size_t max_steps = 10000);

}  // namespace vm
