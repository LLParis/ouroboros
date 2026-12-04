#include "disasm.hpp"

#include <stdexcept>

#include "opcode.hpp"

std::string disassemble(const Program& program) {
    const std::vector<long long>& code = program.code;
    std::string out;
    for (std::size_t pc = 0; pc < code.size();) {
        if (code[pc] < 0 || code[pc] >= op_count) throw std::invalid_argument("unknown instruction");
        const OpInfo& op = info(static_cast<Op>(code[pc]));
        out += op.mnemonic;
        if (op.operands != 0) {
            if (pc + 1 >= code.size()) throw std::invalid_argument("instruction cut short");
            out += " " + std::to_string(code[pc + 1]);
        }
        out += "\n";
        pc += 1 + static_cast<std::size_t>(op.operands);
    }
    return out;
}
