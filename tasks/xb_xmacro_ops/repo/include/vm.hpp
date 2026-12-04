#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "ops.hpp"

namespace vm {

// A program is a row of bytes: the code of an instruction, followed by its operand byte
// when the instruction has one. An operand is a signed 8-bit number.
using Program = std::vector<std::uint8_t>;

enum class Status {
    kOk,
    kBadOpcode,       // the byte at pc is not the code of any instruction
    kTruncated,       // the instruction has an operand but the program ends before it
    kStackUnderflow,  // the stack holds fewer values than the instruction's arity
    kDivideByZero,
    kBadJump,         // a jump that is taken would leave the program
    kStepLimit,       // max_steps instructions were carried out and the program has not ended
};

// "ok", "bad opcode", "truncated", "stack underflow", "divide by zero", "bad jump",
// "step limit".
const char* status_name(Status status);

struct Result {
    Status status = Status::kOk;
    std::size_t pc = 0;       // see run()
    std::vector<long> stack;  // bottom first
    std::size_t steps = 0;    // how many instructions were carried out
};

// Told about every instruction that was carried out, in order.
class Tracer {
public:
    virtual ~Tracer();
    virtual void on_step(std::size_t pc, Op op) = 0;
};

// Runs `program` from offset 0 with an empty stack.
//
// What the instructions do ("top" is the last value pushed):
//   push n   pushes the operand n            pop    removes the top
//   dup      pushes a copy of the top        swap   exchanges the two top values
//   add sub mul div   replace the two top values a (below) and b (top) by a+b, a-b,
//                     a*b, a/b; division truncates toward zero
//   neg      replaces the top by its negation
//   jmp k    continues at offset (offset after this instruction) + k
//   jmpz k   removes the top and does what jmp k does when the removed value was 0
//   halt     ends the program
//
// The program also ends when control reaches the offset just past its last byte, which
// is a valid target for a jump. Any other target outside the program is a bad jump.
//
// The run ends with kOk, with pc at the offset after the last instruction carried out
// (or where the jump that ended the program went), or with the first failure. An
// instruction that fails is not carried out at all: the result has the stack exactly as
// it was before that instruction, pc is the offset of that instruction, the tracer is
// not told about it and it does not count as a step. The Status list above is in the
// order in which the conditions are checked for one instruction, except that kStepLimit
// is checked before anything else about the next instruction.
Result run(const Program& program, Tracer* tracer = nullptr, std::size_t max_steps = 10000);

}  // namespace vm
