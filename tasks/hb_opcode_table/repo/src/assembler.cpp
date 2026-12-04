#include "assembler.hpp"

#include <cctype>
#include <cstddef>
#include <map>
#include <sstream>
#include <vector>

#include "opcode.hpp"

namespace {

bool is_number(const std::string& text) {
    std::size_t i = text[0] == '-' ? 1 : 0;
    if (i == text.size()) return false;
    for (; i < text.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(text[i]))) return false;
    }
    return true;
}

bool is_name(const std::string& text) {
    if (text.empty() || std::isdigit(static_cast<unsigned char>(text[0]))) return false;
    for (char c : text) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') return false;
    }
    return true;
}


}  // namespace

Program assemble(const std::string& source) {
    Program program;
    std::vector<long long>& code = program.code;
    std::map<std::string, long long> labels;
    std::istringstream lines(source);
    std::string raw;
    int line = 0;
    while (std::getline(lines, raw)) {
        std::istringstream words(raw.substr(0, raw.find(';')));
        std::string word;
        if (!(words >> word)) continue;
        ++line;
        if (word.back() == ':') {
            word.pop_back();
            if (!is_name(word)) throw AsmError(line, "'" + word + "' is not a label name");
            if (labels.count(word) != 0) throw AsmError(line, "label '" + word + "' is defined twice");
            labels[word] = static_cast<long long>(code.size());
            if (!(words >> word)) continue;
        }
        const OpInfo* op = find_op(word);
        if (op == nullptr) throw AsmError(line, "unknown instruction '" + word + "'");
        code.push_back(static_cast<long long>(op->op));
        std::string operand;
        std::string surplus;
        const bool has_operand = static_cast<bool>(words >> operand);
        if (has_operand != (op->operands == 1)) throw AsmError(line, "wrong number of operands for " + word);
        if (words >> surplus) throw AsmError(line, "wrong number of operands for " + word);
        if (!has_operand) continue;
        const bool jump = op->op == Op::Jmp || op->op == Op::Jz;
        if (is_number(operand)) {
            code.push_back(std::stoll(operand));
        } else if (jump && is_name(operand)) {
            const auto found = labels.find(operand);
            if (found == labels.end()) throw AsmError(line, "label '" + operand + "' is not defined");
            code.push_back(found->second);
        } else {
            throw AsmError(line, "'" + operand + "' is not a valid operand");
        }
    }
    return program;
}
