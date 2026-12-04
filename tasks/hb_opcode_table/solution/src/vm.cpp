#include "vm.hpp"

#include "opcode.hpp"

namespace {

const int kSlots = 8;

// Enumerator names, for error messages.
const char* const kNames[] = {
#define OP(name, text, operands) #name,
#include "opcodes.def"
#undef OP
};

[[noreturn]] void fail(std::size_t pc, const std::string& what) { throw VmError(pc, what); }

void require_well_formed(const std::vector<long long>& code) {
    const long long size = static_cast<long long>(code.size());
    std::vector<bool> starts(code.size() + 1, false);
    starts[code.size()] = true;
    for (std::size_t pc = 0; pc < code.size();) {
        if (code[pc] < 0 || code[pc] >= op_count) fail(pc, "unknown instruction");
        const OpInfo& op = info(static_cast<Op>(code[pc]));
        if (pc + static_cast<std::size_t>(op.operands) >= code.size() && op.operands != 0) {
            fail(pc, "instruction cut short");
        }
        starts[pc] = true;
        pc += 1 + static_cast<std::size_t>(op.operands);
    }
    for (std::size_t pc = 0; pc < code.size();) {
        const OpInfo& op = info(static_cast<Op>(code[pc]));
        if (op.op == Op::Jmp || op.op == Op::Jz) {
            const long long target = code[pc + 1];
            if (target < 0 || target > size) fail(pc, "jump out of the program");
            if (!starts[static_cast<std::size_t>(target)]) fail(pc, "jump into the middle of an instruction");
        }
        if (op.op == Op::Load || op.op == Op::Store) {
            if (code[pc + 1] < 0 || code[pc + 1] >= kSlots) fail(pc, "no such slot");
        }
        pc += 1 + static_cast<std::size_t>(op.operands);
    }
}

}  // namespace

RunResult run(const Program& program, std::size_t max_steps) {
    const std::vector<long long>& code = program.code;
    require_well_formed(code);
    RunResult result;
    std::vector<long long>& stack = result.stack;
    long long slots[kSlots] = {};
    std::size_t pc = 0;
    while (pc < code.size()) {
        const std::size_t at = pc;
        const Op op = static_cast<Op>(code[pc]);
        const int operands = info(op).operands;
        const long long n = operands != 0 ? code[pc + 1] : 0;
        if (result.steps == max_steps) fail(at, "step limit reached");
        ++result.steps;
        pc += 1 + static_cast<std::size_t>(operands);
        auto pop = [&]() {
            if (stack.empty()) fail(at, std::string("stack underflow in ") + kNames[static_cast<int>(op)]);
            const long long value = stack.back();
            stack.pop_back();
            return value;
        };
        switch (op) {
            case Op::Push:
                stack.push_back(n);
                break;
            case Op::Pop:
                pop();
                break;
            case Op::Dup: {
                const long long a = pop();
                stack.push_back(a);
                stack.push_back(a);
                break;
            }
            case Op::Swap: {
                const long long b = pop();
                const long long a = pop();
                stack.push_back(b);
                stack.push_back(a);
                break;
            }
            case Op::Add: {
                const long long b = pop();
                const long long a = pop();
                stack.push_back(a + b);
                break;
            }
            case Op::Sub: {
                const long long b = pop();
                const long long a = pop();
                stack.push_back(a - b);
                break;
            }
            case Op::Mul: {
                const long long b = pop();
                const long long a = pop();
                stack.push_back(a * b);
                break;
            }
            case Op::Div: {
                const long long b = pop();
                const long long a = pop();
                if (b == 0) fail(at, "division by zero");
                stack.push_back(a / b);
                break;
            }
            case Op::Mod: {
                const long long b = pop();
                const long long a = pop();
                if (b == 0) fail(at, "division by zero");
                stack.push_back(a % b);
                break;
            }
            case Op::Neg:
                stack.push_back(-pop());
                break;
            case Op::Load:
                stack.push_back(slots[n]);
                break;
            case Op::Store:
                slots[n] = pop();
                break;
            case Op::Jmp:
                pc = static_cast<std::size_t>(n);
                break;
            case Op::Jz:
                if (pop() == 0) pc = static_cast<std::size_t>(n);
                break;
            case Op::Print:
                result.output.push_back(pop());
                break;
            case Op::Halt:
                return result;
        }
    }
    return result;
}
