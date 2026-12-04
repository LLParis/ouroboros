#include "tools.hpp"

#include <cstdlib>
#include <sstream>

namespace vm {

namespace {

// Bytes per instruction, in table order.
const std::size_t kWidth[] = {
#define OP(id, code, mnemonic, arity, operand) 1 + operand,
#include "op_table.def"
#undef OP
};

static_assert(sizeof(kWidth) / sizeof(kWidth[0]) == kOpCount, "kOpCount is the number of rows of the table");

std::size_t width_of(Op op) {
    const std::vector<Op>& ops = all_ops();
    for (std::size_t i = 0; i < ops.size(); ++i) {
        if (ops[i] == op) return kWidth[i];
    }
    return 1;
}

class ListTracer : public Tracer {
public:
    void on_step(std::size_t pc, Op op) override {
        if (!text.empty()) text += " ";
        text += std::to_string(pc) + ":" + op_name(op);
    }
    std::string text;
};

}  // namespace

bool assemble(const std::string& source, Program& program, std::string& error) {
    Program built;
    std::istringstream lines(source);
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        const std::string where = "line " + std::to_string(number) + ": ";
        std::istringstream words(line.substr(0, line.find(';')));
        std::string mnemonic;
        if (!(words >> mnemonic)) continue;
        const std::optional<Op> op = parse_op(mnemonic);
        if (!op) {
            error = where + "unknown instruction '" + mnemonic + "'";
            return false;
        }
        built.push_back(static_cast<std::uint8_t>(*op));
        std::string operand;
        const bool given = static_cast<bool>(words >> operand);
        if (given != op_has_operand(*op)) {
            error = where + "'" + mnemonic + (given ? "' takes no number" : "' needs a number");
            return false;
        }
        if (!given) continue;
        char* end = nullptr;
        const long value = std::strtol(operand.c_str(), &end, 10);
        if (*end != '\0' || value < -128 || value > 127) {
            error = where + "bad number '" + operand + "'";
            return false;
        }
        built.push_back(static_cast<std::uint8_t>(static_cast<std::int8_t>(value)));
    }
    program = built;
    return true;
}

std::string disassemble(const Program& program) {
    std::string out;
    std::size_t offset = 0;
    while (offset < program.size()) {
        out += std::to_string(offset) + ": ";
        const std::optional<Op> op = op_from_code(program[offset]);
        if (!op) {
            out += ".byte " + std::to_string(program[offset]) + "\n";
            ++offset;
            continue;
        }
        out += op_name(*op);
        if (width_of(*op) == 2) {
            if (offset + 1 < program.size()) {
                out += " " + std::to_string(static_cast<std::int8_t>(program[offset + 1]));
            } else {
                out += " ?";
            }
        }
        out += "\n";
        offset += width_of(*op);
    }
    return out;
}

std::string trace(const Program& program, std::size_t max_steps) {
    ListTracer tracer;
    run(program, &tracer, max_steps);
    return tracer.text;
}

}  // namespace vm
