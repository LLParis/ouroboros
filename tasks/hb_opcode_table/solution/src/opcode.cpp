#include "opcode.hpp"

#include <cctype>
#include <string>

namespace {

const OpInfo kTable[] = {
#define OP(name, text, operands) {Op::name, text, operands},
#include "opcodes.def"
#undef OP
};

}  // namespace

const OpInfo& info(Op op) { return kTable[static_cast<int>(op)]; }

const OpInfo* find_op(std::string_view mnemonic) {
    for (const OpInfo& entry : kTable) {
        const std::string_view known = entry.mnemonic;
        if (known.size() != mnemonic.size()) continue;
        bool same = true;
        for (std::size_t i = 0; i < known.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(mnemonic[i])) != known[i]) same = false;
        }
        if (same) return &entry;
    }
    return nullptr;
}
