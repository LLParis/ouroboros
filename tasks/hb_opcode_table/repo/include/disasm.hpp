#pragma once
#include <string>

#include "program.hpp"

// One line per instruction, "<mnemonic>\n" or "<mnemonic> <operand>\n", with
// mnemonics as include/opcodes.def spells them and operands as numbers.
// Assembling the text gives the program back. Throws std::invalid_argument
// when the program breaks rule F1 or F2 of include/program.hpp.
std::string disassemble(const Program& program);
