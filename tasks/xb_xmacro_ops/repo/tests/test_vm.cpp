#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "ops.hpp"
#include "vm.hpp"
#include "tools.hpp"

using vm::Op;
using vm::Status;

static vm::Program build(const std::string& source) {
    vm::Program program;
    std::string error;
    if (!vm::assemble(source, program, error)) throw std::runtime_error(error);
    return program;
}

TEST(table_has_twelve_rows) {
    CHECK_EQ(vm::kOpCount, std::size_t(12));
    CHECK_EQ(vm::all_ops().size(), std::size_t(12));
    CHECK(vm::all_ops().front() == Op::kPush);
    CHECK(vm::all_ops().back() == Op::kHalt);
}

TEST(rows_by_instruction) {
    CHECK(std::string(vm::op_name(Op::kPush)) == "push");
    CHECK(std::string(vm::op_name(Op::kJumpZero)) == "jmpz");
    CHECK(std::string(vm::op_name(Op::kHalt)) == "halt");
    CHECK_EQ(vm::op_arity(Op::kSwap), 2);
    CHECK_EQ(vm::op_arity(Op::kNeg), 1);
    CHECK(vm::op_has_operand(Op::kJump));
    CHECK(!vm::op_has_operand(Op::kAdd));
}

TEST(instructions_by_mnemonic_and_code) {
    CHECK(vm::parse_op("add") == Op::kAdd);
    CHECK(vm::parse_op("halt") == Op::kHalt);
    CHECK(!vm::parse_op("nope"));
    CHECK(vm::op_from_code(0x10) == Op::kAdd);
    CHECK(vm::op_from_code(0x3f) == Op::kHalt);
}

TEST(arithmetic) {
    const vm::Result result = vm::run(build("push 6\npush 7\nmul\npush 2\nsub\n"));
    CHECK(result.status == Status::kOk);
    CHECK(result.stack == std::vector<long>{40});
    CHECK_EQ(result.steps, std::size_t(5));
    CHECK_EQ(result.pc, std::size_t(8));
}

TEST(countdown_loop) {
    const vm::Program program = build(
        "push 3\n"
        "dup        ; offset 2\n"
        "jmpz 5\n"
        "push 1\n"
        "sub\n"
        "jmp -8\n"
        "halt       ; offset 10\n");
    const vm::Result result = vm::run(program);
    CHECK(result.status == Status::kOk);
    CHECK(result.stack == std::vector<long>{0});
    CHECK_EQ(result.steps, std::size_t(19));
    CHECK_EQ(result.pc, std::size_t(11));
}

TEST(listing) {
    const vm::Program program = build("push -2\nneg\njmpz 0\nhalt\n");
    CHECK(vm::disassemble(program) == "0: push -2\n2: neg\n3: jmpz 0\n5: halt\n");
    vm::Program untouched = {1, 2, 3};
    std::string error;
    CHECK(!vm::assemble("push 1\nfrobnicate\n", untouched, error));
    CHECK(error == "line 2: unknown instruction 'frobnicate'");
    CHECK_EQ(untouched.size(), std::size_t(3));
}

TEST(trace_lists_what_ran) {
    CHECK(vm::trace(build("push 1\npush 2\nadd\nhalt\npush 9\n")) == "0:push 2:push 4:add 5:halt");
}

TEST(failures) {
    vm::Result result = vm::run(build("push 1\npush 0\ndiv\n"));
    CHECK(result.status == Status::kDivideByZero);
    CHECK_EQ(result.pc, std::size_t(4));
    result = vm::run(build("push 1\nadd\n"));
    CHECK(result.status == Status::kStackUnderflow);
    CHECK_EQ(result.pc, std::size_t(2));
    result = vm::run(vm::Program{0x01, 0x05, 0x99});
    CHECK(result.status == Status::kBadOpcode);
    CHECK(std::string(vm::status_name(result.status)) == "bad opcode");
}

TEST(endless_loop_hits_the_step_limit) {
    const vm::Result result = vm::run(build("jmp -2\n"), nullptr, 50);
    CHECK(result.status == Status::kStepLimit);
    CHECK_EQ(result.pc, std::size_t(0));
}

TEST_MAIN
