#include "opcode.hpp"

#include <string>

namespace {

const OpInfo kTable[] = {
    {Op::Push, "push", 1},   {Op::Pop, "pop", 0},   {Op::Dup, "dup", 0},     {Op::Swap, "swap", 0},
    {Op::Add, "add", 0},     {Op::Sub, "sub", 0},   {Op::Mul, "mul", 0},     {Op::Div, "div", 0},
    {Op::Neg, "neg", 0},     {Op::Load, "load", 1}, {Op::Store, "store", 1}, {Op::Jmp, "jmp", 1},
    {Op::Jz, "jz", 1},       {Op::Print, "print", 0}, {Op::Halt, "halt", 0},
    {Op::Mod, "mod", 0},
};

}  // namespace

const OpInfo& info(Op op) { return kTable[static_cast<int>(op)]; }

const OpInfo* find_op(const std::string& mnemonic) {
    for (const OpInfo& entry : kTable) {
        if (mnemonic == entry.mnemonic) return &entry;
    }
    return nullptr;
}
