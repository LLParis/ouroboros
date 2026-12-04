#include "vm.hpp"

#include <utility>

namespace vm {

Tracer::~Tracer() = default;

const char* status_name(Status status) {
    switch (status) {
        case Status::kOk:
            return "ok";
        case Status::kBadOpcode:
            return "bad opcode";
        case Status::kTruncated:
            return "truncated";
        case Status::kStackUnderflow:
            return "stack underflow";
        case Status::kDivideByZero:
            return "divide by zero";
        case Status::kBadJump:
            return "bad jump";
        case Status::kStepLimit:
            return "step limit";
    }
    return "?";
}

Result run(const Program& program, Tracer* tracer, std::size_t max_steps) {
    Result result;
    std::vector<long>& stack = result.stack;
    std::size_t pc = 0;
    const auto fail = [&result, &pc](Status status) {
        result.status = status;
        result.pc = pc;
        return result;
    };
    while (pc < program.size()) {
        if (result.steps >= max_steps) return fail(Status::kStepLimit);
        const std::optional<Op> decoded = op_from_code(program[pc]);
        if (!decoded) return fail(Status::kBadOpcode);
        const Op op = *decoded;
        long operand = 0;
        std::size_t next = pc + 1;
        if (op_has_operand(op)) {
            if (next >= program.size()) return fail(Status::kTruncated);
            operand = static_cast<std::int8_t>(program[next]);
            ++next;
        }
        if (stack.size() < static_cast<std::size_t>(op_arity(op))) return fail(Status::kStackUnderflow);
        bool halted = false;
        switch (op) {
            case Op::kPush:
                stack.push_back(operand);
                break;
            case Op::kPop:
                stack.pop_back();
                break;
            case Op::kDup:
                stack.push_back(stack.back());
                break;
            case Op::kSwap:
                std::swap(stack[stack.size() - 1], stack[stack.size() - 2]);
                break;
            case Op::kAdd:
            case Op::kSub:
            case Op::kMul:
            case Op::kDiv: {
                const long b = stack.back();
                const long a = stack[stack.size() - 2];
                if (op == Op::kDiv && b == 0) return fail(Status::kDivideByZero);
                stack.pop_back();
                if (op == Op::kAdd) stack.back() = a + b;
                if (op == Op::kSub) stack.back() = a - b;
                if (op == Op::kMul) stack.back() = a * b;
                if (op == Op::kDiv) stack.back() = a / b;
                break;
            }
            case Op::kNeg:
                stack.back() = -stack.back();
                break;
            case Op::kJump:
            case Op::kJumpZero: {
                const bool taken = op == Op::kJump || stack.back() == 0;
                if (taken) {
                    const long target = static_cast<long>(next) + operand;
                    if (target < 0 || target > static_cast<long>(program.size())) return fail(Status::kBadJump);
                    next = static_cast<std::size_t>(target);
                }
                if (op == Op::kJumpZero) stack.pop_back();
                break;
            }
            case Op::kHalt:
                halted = true;
                break;
        }
        ++result.steps;
        if (tracer != nullptr) tracer->on_step(pc, op);
        pc = next;
        if (halted) break;
    }
    result.pc = pc;
    return result;
}

}  // namespace vm
