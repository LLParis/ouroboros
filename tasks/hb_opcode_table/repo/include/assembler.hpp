#pragma once
#include <stdexcept>
#include <string>

#include "program.hpp"

// Source syntax, one statement per line:
//
//     [label:] [mnemonic [operand]] [; comment]
//
//   A1  Tokens are separated by spaces or tabs. A ';' starts a comment that
//       runs to the end of the line. A line may be empty, hold only a
//       comment, or hold only a label.
//   A2  Mnemonics are found with find_op (include/opcode.hpp), so they may be
//       written in any case.
//   A3  A label is a name directly followed by ':'. Names are made of
//       letters, digits and '_', do not start with a digit, and are case
//       sensitive. A label stands for the word index of the next instruction
//       assembled after it, or for the size of the program when none follows.
//   A4  The operand of jmp and jz is a label or a number. A label may be
//       defined anywhere in the source, before or after the lines that use it.
//   A5  Every other operand is a decimal number, which may start with '-'.
//   A6  Every mistake throws AsmError: an unknown mnemonic, a missing or
//       surplus operand, a malformed operand, a label defined twice (reported
//       at the second definition), a label that is used but never defined
//       (reported at the line that uses it).
//   A7  AsmError::line() is the number of the source line at fault. Lines are
//       numbered from 1 and every line of the source counts, including empty
//       lines and lines that hold only a comment.
class AsmError : public std::runtime_error {
public:
    AsmError(int line, const std::string& what)
        : std::runtime_error("line " + std::to_string(line) + ": " + what), line_(line) {}
    int line() const { return line_; }

private:
    int line_;
};

Program assemble(const std::string& source);
