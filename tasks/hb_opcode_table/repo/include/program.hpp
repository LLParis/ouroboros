#pragma once
#include <vector>

// ---------------------------------------------------------------------------
// Program format
//
// A program is a list of words. An instruction is one word holding its
// number (its position in include/opcodes.def), followed by its operand
// words. Instructions follow each other without gaps, the first at word 0.
//
// A program is well formed when all of this holds:
//   F1  every instruction word is the number of an instruction;
//   F2  no instruction is cut short by the end of the program;
//   F3  the operand of every jmp and jz is the word index at which some
//       instruction of the program starts, or the size of the program
//       (jumping there ends the run);
//   F4  the operand of every load and store is a slot number, 0 to 7.
// ---------------------------------------------------------------------------
struct Program {
    std::vector<long long> code;
};
