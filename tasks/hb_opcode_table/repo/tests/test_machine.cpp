#include <cstddef>
#include <string>
#include <vector>

#include "assembler.hpp"
#include "disasm.hpp"
#include "mini_test.hpp"
#include "opcode.hpp"
#include "vm.hpp"

using Words = std::vector<long long>;

static Words output_of(const std::string& source) { return run(assemble(source)).output; }

TEST(instruction_table) {
    CHECK_EQ(op_count, 16);
    CHECK(std::string(info(Op::Push).mnemonic) == "push");
    CHECK(std::string(info(Op::Store).mnemonic) == "store");
    CHECK_EQ(info(Op::Store).operands, 1);
    CHECK(std::string(info(Op::Mod).mnemonic) == "mod");
    CHECK(find_op("jz") != nullptr);
    CHECK(find_op("jz")->op == Op::Jz);
    CHECK(find_op("jump") == nullptr);
}

TEST(assemble_words) {
    const Program program = assemble("push 2\npush 3\nadd\nprint\nhalt\n");
    CHECK(program.code == (Words{0, 2, 0, 3, 4, 14, 15}));
}

TEST(arithmetic) {
    CHECK(output_of("push 2\npush 3\nadd\nprint\n") == Words{5});
    CHECK(output_of("push 10\npush 4\nsub\nprint\n") == Words{6});
    CHECK(output_of("push 6\npush 7\nmul\nprint\n") == Words{42});
    CHECK(output_of("push 17\npush 5\ndiv\nprint\npush 17\npush 5\nmod\nprint\n") == (Words{3, 2}));
    CHECK(output_of("push 4\nneg\nprint\n") == Words{-4});
}

TEST(stack_instructions) {
    CHECK(output_of("push 1\npush 2\nswap\nprint\nprint\n") == (Words{1, 2}));
    CHECK(output_of("push 9\ndup\nadd\nprint\n") == Words{18});
    CHECK(output_of("push 1\npush 2\npop\nprint\n") == Words{1});
    const RunResult result = run(assemble("push 5\npush 6\nhalt\npush 7\n"));
    CHECK(result.stack == (Words{5, 6}));
    CHECK_EQ(result.steps, std::size_t(3));
}

TEST(slots) {
    CHECK(output_of("push 11\nstore 3\nload 3\nload 3\nadd\nprint\nload 0\nprint\n") == (Words{22, 0}));
}

TEST(countdown_loop) {
    const std::string source =
        "push 3\n"
        "store 0\n"
        "again:          ; word 4\n"
        "load 0\n"
        "print\n"
        "load 0\n"
        "push 1\n"
        "sub\n"
        "dup\n"
        "store 0\n"
        "jz 19\n"
        "jmp again\n";
    CHECK(output_of(source) == (Words{3, 2, 1}));
}

TEST(disassemble_gives_the_source_back) {
    const std::string source = "push 7\nstore 1\nload 1\njz 9\njmp 0\nmod\nprint\nhalt\n";
    const Program program = assemble(source);
    CHECK(disassemble(program) == source);
    CHECK(assemble(disassemble(program)).code == program.code);
}

TEST(assembler_errors_name_the_line) {
    int line = 0;
    try {
        assemble("push 1\nbogus\n");
    } catch (const AsmError& error) {
        line = error.line();
    }
    CHECK_EQ(line, 2);
    line = 0;
    try {
        assemble("push\n");
    } catch (const AsmError& error) {
        line = error.line();
    }
    CHECK_EQ(line, 1);
}

TEST(machine_errors) {
    bool underflow = false;
    try {
        run(assemble("push 1\nadd\n"));
    } catch (const VmError& error) {
        underflow = error.pc() == 2;
    }
    CHECK(underflow);
    bool by_zero = false;
    try {
        run(assemble("push 1\npush 0\ndiv\n"));
    } catch (const VmError& error) {
        by_zero = error.pc() == 4;
    }
    CHECK(by_zero);
}

TEST_MAIN
