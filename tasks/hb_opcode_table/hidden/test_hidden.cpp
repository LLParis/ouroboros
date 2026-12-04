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

static int error_line(const std::string& source) {
    try {
        assemble(source);
    } catch (const AsmError& error) {
        return error.line();
    }
    return 0;
}

static bool refused(const Words& code) {
    try {
        run(Program{code});
    } catch (const VmError&) {
        return true;
    }
    return false;
}

TEST(table_follows_the_list) {
    const char* const expected[] = {"push", "pop", "dup", "swap", "add", "sub", "mul", "div",
                                    "mod",  "neg", "load", "store", "jmp", "jz", "print", "halt"};
    for (int i = 0; i < op_count; ++i) {
        const OpInfo& entry = info(static_cast<Op>(i));
        CHECK(static_cast<int>(entry.op) == i);
        CHECK(std::string(entry.mnemonic) == expected[i]);
        CHECK(find_op(expected[i]) == &entry);
    }
    CHECK_EQ(info(Op::Load).operands, 1);
    CHECK_EQ(info(Op::Neg).operands, 0);
}

TEST(labels_may_be_used_before_they_are_defined) {
    CHECK(output_of("jmp skip\npush 1\nprint\nskip:\npush 2\nprint\n") == Words{2});
    const Program program = assemble("push 0\njz done\npush 5\nprint\ndone:\n");
    CHECK(program.code == (Words{0, 0, 13, 7, 0, 5, 14}));
    CHECK(run(program).output.empty());
}

TEST(loop_with_labels_both_ways) {
    const std::string source =
        "        push 4\n"
        "        store 2\n"
        "top:    load 2\n"
        "        jz out\n"
        "        load 2\n"
        "        dup\n"
        "        mul\n"
        "        print\n"
        "        load 2\n"
        "        push 1\n"
        "        sub\n"
        "        store 2\n"
        "        jmp top\n"
        "out:    halt\n";
    CHECK(output_of(source) == (Words{16, 9, 4, 1}));
}

TEST(a_missing_label_is_reported_where_it_is_used) {
    CHECK_EQ(error_line("push 1\njmp nowhere\npush 2\n"), 2);
    CHECK_EQ(error_line("here:\njz Here\n"), 2);
}

TEST(every_source_line_counts) {
    CHECK_EQ(error_line("; header\n\npush 1\n\n   ; note\nbogus 3\n"), 6);
    CHECK_EQ(error_line("\n\n\npush\n"), 4);
    CHECK_EQ(error_line("a:\npush 1\n\n; again\na:\n"), 5);
    CHECK_EQ(error_line("; one\n; two\njmp missing\n"), 3);
}

TEST(jz_takes_its_value_off_the_stack_when_it_jumps) {
    CHECK(output_of("push 7\npush 0\njz 6\nprint\n") == Words{7});
    const RunResult taken = run(assemble("push 7\npush 0\njz 6\n"));
    CHECK(taken.stack == Words{7});
    const RunResult not_taken = run(assemble("push 7\npush 3\njz 6\n"));
    CHECK(not_taken.stack == Words{7});
}

TEST(the_step_limit_is_exact) {
    const Program five = assemble("push 1\npush 2\nadd\nprint\nhalt\n");
    const RunResult result = run(five, 5);
    CHECK_EQ(result.steps, std::size_t(5));
    CHECK(result.output == Words{3});
    bool threw = false;
    try {
        run(five, 4);
    } catch (const VmError&) {
        threw = true;
    }
    CHECK(threw);
    const Program four = assemble("push 1\npush 2\nadd\nprint\n");
    CHECK_EQ(run(four, 4).steps, std::size_t(4));
}

TEST(endless_programs_are_stopped) {
    bool threw = false;
    try {
        run(assemble("spin: jmp spin\n"), 1000);
    } catch (const VmError& error) {
        threw = error.pc() == 0;
    }
    CHECK(threw);
    CHECK(run(Program{}, 0).output.empty());
}

TEST(jumps_must_land_on_instructions) {
    CHECK(refused(Words{0, 15, 12, 1}));
    CHECK(refused(Words{0, 0, 13, 1, 15}));
    CHECK(refused(Words{15, 12, 2, 0, 9}));
    CHECK(!refused(Words{0, 15, 12, 4}));
    CHECK(!refused(Words{0, 15, 12, 2 + 2}));
    CHECK(refused(Words{12, 3}));
    CHECK(refused(Words{12, -1}));
}

TEST(malformed_programs_are_refused_unreached_parts_included) {
    CHECK(refused(Words{15, 99}));
    CHECK(refused(Words{15, 0}));
    CHECK(refused(Words{15, 10, 8}));
    CHECK(refused(Words{15, 11, -1}));
    CHECK(refused(Words{15, 13, 4, 10, 2}));
    CHECK(!refused(Words{15, 10, 7}));
}

TEST(mnemonics_in_any_case) {
    CHECK(output_of("PUSH 4\nPush 5\nAdD\nPrint\nHALT\n") == Words{9});
    CHECK(find_op("JMP") != nullptr);
    CHECK(find_op("JMP") == find_op("jmp"));
    CHECK(find_op("Store")->op == Op::Store);
    CHECK(find_op("stor") == nullptr);
    CHECK(find_op("stores") == nullptr);
}

TEST(division_rules) {
    CHECK(output_of("push -7\npush 2\ndiv\nprint\n") == Words{-3});
    CHECK(output_of("push -7\npush 2\nmod\nprint\n") == Words{-1});
    CHECK(output_of("push 7\npush -2\nmod\nprint\n") == Words{1});
    bool by_zero = false;
    try {
        run(assemble("push 1\npush 0\nmod\n"));
    } catch (const VmError& error) {
        by_zero = error.pc() == 4;
    }
    CHECK(by_zero);
}

TEST(layout_comments_and_operand_mistakes) {
    CHECK(output_of("start:\tpush 6 ; six\n\tprint;now\n; done\n") == Words{6});
    CHECK(output_of("only_a_label:\n").empty());
    CHECK_EQ(error_line("push 1 2\n"), 1);
    CHECK_EQ(error_line("add 3\n"), 1);
    CHECK_EQ(error_line("push 1\njmp\n"), 2);
    CHECK_EQ(error_line("push x\n"), 1);
    CHECK_EQ(error_line("9lives:\n"), 1);
}

TEST(every_instruction_survives_a_round_trip) {
    Words code;
    for (int i = 0; i < op_count; ++i) {
        const OpInfo& entry = info(static_cast<Op>(i));
        code.push_back(i);
        if (entry.operands != 0) code.push_back(0);
    }
    const Program program{code};
    const std::string text = disassemble(program);
    CHECK(assemble(text).code == code);
    CHECK(text.find("load 0\nstore 0\njmp 0\njz 0\nprint\nhalt\n") != std::string::npos);
}

TEST_MAIN
