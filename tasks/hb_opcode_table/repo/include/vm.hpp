#pragma once
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "program.hpp"

// Thrown by run(). pc() is the word index of the instruction at fault.
class VmError : public std::runtime_error {
public:
    VmError(std::size_t pc, const std::string& what)
        : std::runtime_error(what + " at word " + std::to_string(pc)), pc_(pc) {}
    std::size_t pc() const { return pc_; }

private:
    std::size_t pc_;
};

struct RunResult {
    std::vector<long long> output;  // what print appended, in order
    std::vector<long long> stack;   // the stack when the run ended, top last
    std::size_t steps = 0;          // instructions executed, the final halt included
};

// Runs a program from word 0 with an empty stack and eight slots that hold 0.
//
//   M1  The run ends at halt, or when execution reaches the end of the code.
//   M2  A program that is not well formed (include/program.hpp) is refused
//       with VmError before any of its instructions is executed, whether or
//       not the faulty instruction would ever have been reached.
//   M3  Each instruction has the stack effect include/opcodes.def gives it.
//       An instruction that needs more values than the stack holds, and a
//       division or remainder by zero, throw VmError.
//   M4  max_steps bounds the work: a run that ends after executing max_steps
//       instructions or fewer completes normally, and a run that would
//       execute more throws VmError.
RunResult run(const Program& program, std::size_t max_steps = 100000);
