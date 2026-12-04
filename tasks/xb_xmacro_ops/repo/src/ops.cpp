#include "ops.hpp"

namespace vm {

namespace {

struct Row {
    Op op;
    const char* mnemonic;
    int arity;
    bool has_operand;
};

const Row kTable[] = {
#define OP(id, code, mnemonic, arity, operand) {Op::id, mnemonic, arity, operand != 0},
#include "op_table.def"
#undef OP
};

const Row* find(Op op) {
    const std::size_t index = static_cast<std::size_t>(op);
    return index < sizeof(kTable) / sizeof(kTable[0]) ? &kTable[index] : nullptr;
}

}  // namespace

const char* op_name(Op op) {
    const Row* row = find(op);
    return row == nullptr ? "?" : row->mnemonic;
}

int op_arity(Op op) {
    const Row* row = find(op);
    return row == nullptr ? -1 : row->arity;
}

bool op_has_operand(Op op) {
    const Row* row = find(op);
    return row != nullptr && row->has_operand;
}

std::optional<Op> parse_op(const std::string& mnemonic) {
    for (const Row& row : kTable) {
        if (mnemonic.compare(0, std::string(row.mnemonic).size(), row.mnemonic) == 0) return row.op;
    }
    return std::nullopt;
}

std::optional<Op> op_from_code(std::uint8_t code) {
    if (code > static_cast<std::uint8_t>(kTable[sizeof(kTable) / sizeof(kTable[0]) - 1].op)) return std::nullopt;
    return static_cast<Op>(code);
}

const std::vector<Op>& all_ops() {
    static const std::vector<Op> ops = [] {
        std::vector<Op> list;
        for (const Row& row : kTable) list.push_back(row.op);
        return list;
    }();
    return ops;
}

}  // namespace vm
