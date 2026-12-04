#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "tools.hpp"
#include "vm.hpp"
#include "ops.hpp"
#include "mini_test.hpp"

using vm::Op;
using vm::Status;

int client_value();

static vm::Program build(const std::string& source) {
    vm::Program program;
    std::string error;
    if (!vm::assemble(source, program, error)) throw std::runtime_error(error);
    return program;
}

namespace {
class Recorder : public vm::Tracer {
public:
    void on_step(std::size_t pc, Op op) override { seen.push_back({pc, op}); }
    std::vector<std::pair<std::size_t, Op>> seen;
};
}  // namespace

TEST(header_leaves_no_macro_behind) { CHECK_EQ(client_value(), 41 + 15 + 12); }

TEST(table_order_and_count) {
    static_assert(vm::kOpCount == 12);
    const std::array<Op, vm::kOpCount> expected = {Op::kPush, Op::kPop, Op::kDup,  Op::kSwap, Op::kAdd,      Op::kSub,
                                                   Op::kMul,  Op::kDiv, Op::kNeg,  Op::kJumpZero, Op::kJump, Op::kHalt};
    CHECK(vm::all_ops() == std::vector<Op>(expected.begin(), expected.end()));
    CHECK(&vm::all_ops() == &vm::all_ops());
    CHECK_EQ(static_cast<int>(Op::kJumpZero), 0x21);
    for (const Op op : vm::all_ops()) {
        CHECK(vm::op_arity(op) >= 0);
        CHECK(std::string(vm::op_name(op)) != "?");
    }
}

TEST(mnemonics_match_exactly) {
    CHECK(vm::parse_op("jmpz") == Op::kJumpZero);
    CHECK(vm::parse_op("jmp") == Op::kJump);
    CHECK(!vm::parse_op("pushx"));
    CHECK(!vm::parse_op("pu"));
    CHECK(!vm::parse_op(""));
    CHECK(!vm::parse_op("ADD"));
    CHECK(!vm::parse_op("add "));
    CHECK(!vm::parse_op("halting"));
    for (const Op op : vm::all_ops()) CHECK(vm::parse_op(vm::op_name(op)) == op);
    vm::Program program;
    std::string error;
    CHECK(!vm::assemble("jmpzz 1\n", program, error));
    CHECK(vm::assemble("push 0\njmpz 0\n", program, error));
    CHECK(vm::run(program).stack.empty());
}

TEST(codes_without_a_row) {
    for (const int code : {0x00, 0x05, 0x0f, 0x15, 0x22, 0x3e, 0x40, 0xff}) {
        CHECK(!vm::op_from_code(static_cast<std::uint8_t>(code)));
        CHECK(std::string(vm::op_name(static_cast<Op>(code))) == "?");
        CHECK_EQ(vm::op_arity(static_cast<Op>(code)), -1);
        CHECK(!vm::op_has_operand(static_cast<Op>(code)));
    }
    for (const Op op : vm::all_ops()) CHECK(vm::op_from_code(static_cast<std::uint8_t>(op)) == op);
    CHECK(vm::disassemble(vm::Program{0x05, 0x02, 0x00, 0x01}) == "0: .byte 5\n1: pop\n2: .byte 0\n3: push ?\n");
    const vm::Result result = vm::run(vm::Program{0x01, 0x07, 0x05});
    CHECK(result.status == Status::kBadOpcode);
    CHECK_EQ(result.pc, std::size_t(2));
    CHECK(result.stack == std::vector<long>{7});
}

TEST(every_instruction_checks_its_arity) {
    for (const char* source : {"pop\n", "dup\n", "neg\n", "jmpz 0\n", "swap\n", "add\n", "push 1\nswap\n"}) {
        const vm::Result result = vm::run(build(source));
        CHECK(result.status == Status::kStackUnderflow);
    }
    const vm::Result result = vm::run(build("push 4\npop\npop\npush 9\n"));
    CHECK(result.status == Status::kStackUnderflow);
    CHECK_EQ(result.pc, std::size_t(3));
    CHECK(result.stack.empty());
    CHECK_EQ(result.steps, std::size_t(2));
    CHECK(std::string(vm::status_name(result.status)) == "stack underflow");
}

TEST(failed_division_leaves_the_stack) {
    const vm::Result result = vm::run(build("push 9\npush 5\npush 0\ndiv\npush 1\n"));
    CHECK(result.status == Status::kDivideByZero);
    CHECK_EQ(result.pc, std::size_t(6));
    CHECK(result.stack == (std::vector<long>{9, 5, 0}));
    CHECK_EQ(result.steps, std::size_t(3));
    CHECK(vm::run(build("push -7\npush 2\ndiv\n")).stack == std::vector<long>{-3});
    CHECK(vm::run(build("push 7\npush -2\ndiv\n")).stack == std::vector<long>{-3});
}

TEST(step_limit_is_exact) {
    Recorder recorder;
    vm::Result result = vm::run(build("push 1\npop\njmp -5\n"), &recorder, 10);
    CHECK(result.status == Status::kStepLimit);
    CHECK_EQ(result.steps, std::size_t(10));
    CHECK_EQ(recorder.seen.size(), std::size_t(10));
    CHECK_EQ(result.pc, std::size_t(2));
    CHECK(result.stack == std::vector<long>{1});
    result = vm::run(build("push 1\n"), nullptr, 0);
    CHECK(result.status == Status::kStepLimit);
    CHECK_EQ(result.steps, std::size_t(0));
    CHECK(result.stack.empty());
    result = vm::run(build("push 1\npush 2\nadd\n"), nullptr, 3);
    CHECK(result.status == Status::kOk);
    CHECK_EQ(result.steps, std::size_t(3));
    result = vm::run(build("push 1\npush 2\nhalt\n"), nullptr, 3);
    CHECK(result.status == Status::kOk);
    result = vm::run(vm::Program{}, nullptr, 0);
    CHECK(result.status == Status::kOk);
}

TEST(jump_targets) {
    vm::Result result = vm::run(build("push 5\njmp 2\npush 6\n"));
    CHECK(result.status == Status::kOk);
    CHECK(result.stack == std::vector<long>{5});
    CHECK_EQ(result.pc, std::size_t(6));
    CHECK_EQ(result.steps, std::size_t(2));
    result = vm::run(build("push 5\njmp 3\npush 6\n"));
    CHECK(result.status == Status::kBadJump);
    CHECK_EQ(result.pc, std::size_t(2));
    CHECK(result.stack == std::vector<long>{5});
    result = vm::run(build("push 0\njmpz -9\n"));
    CHECK(result.status == Status::kBadJump);
    CHECK(result.stack == std::vector<long>{0});
    CHECK_EQ(result.steps, std::size_t(1));
    result = vm::run(build("push 3\njmpz 100\npush 8\n"));
    CHECK(result.status == Status::kOk);
    CHECK(result.stack == std::vector<long>{8});
    result = vm::run(build("jmp -2\n"), nullptr, 4);
    CHECK_EQ(result.steps, std::size_t(4));
}

TEST(truncated_operand) {
    const vm::Result result = vm::run(vm::Program{0x01, 0x02, 0x20});
    CHECK(result.status == Status::kTruncated);
    CHECK_EQ(result.pc, std::size_t(2));
    CHECK(result.stack == std::vector<long>{2});
    CHECK(vm::run(vm::Program{0x21}).status == Status::kTruncated);
    CHECK(vm::run(vm::Program{0x99, 0x21}).status == Status::kBadOpcode);
}

TEST(stack_instructions) {
    CHECK(vm::run(build("push 1\npush 2\nswap\n")).stack == (std::vector<long>{2, 1}));
    CHECK(vm::run(build("push 4\ndup\ndup\nmul\nadd\n")).stack == std::vector<long>{20});
    CHECK(vm::run(build("push -128\nneg\npush 127\n")).stack == (std::vector<long>{128, 127}));
    CHECK(vm::run(build("push 100\npush 100\nmul\npush 100\nmul\n")).stack == std::vector<long>{1000000});
    CHECK(vm::run(build("push 3\npush 10\nsub\n")).stack == std::vector<long>{-7});
    const vm::Result halted = vm::run(build("push 1\nhalt\npush 2\n"));
    CHECK(halted.stack == std::vector<long>{1});
    CHECK_EQ(halted.pc, std::size_t(3));
    CHECK_EQ(halted.steps, std::size_t(2));
}

TEST(tracer_sees_what_was_carried_out) {
    Recorder recorder;
    const vm::Result result = vm::run(build("push 2\ndup\nsub\njmpz 1\nhalt\npush 0\npush 0\ndiv\n"), &recorder);
    CHECK(result.status == Status::kDivideByZero);
    CHECK_EQ(recorder.seen.size(), std::size_t(6));
    CHECK_EQ(result.steps, std::size_t(6));
    CHECK(recorder.seen[3] == (std::pair<std::size_t, Op>{4, Op::kJumpZero}));
    CHECK(recorder.seen[4] == (std::pair<std::size_t, Op>{7, Op::kPush}));
    CHECK(vm::trace(build("push 1\njmp 1\nhalt\nneg\n")) == "0:push 2:jmp 5:neg");
    CHECK(vm::trace(build("jmp -2\n"), 3) == "0:jmp 0:jmp 0:jmp");
}

TEST(assembler_messages) {
    vm::Program program = {9};
    std::string error;
    CHECK(!vm::assemble("push\n", program, error));
    CHECK(error == "line 1: 'push' needs a number");
    CHECK(!vm::assemble("\n; note\nadd 3\n", program, error));
    CHECK(error == "line 3: 'add' takes no number");
    CHECK(!vm::assemble("push 300\n", program, error));
    CHECK(error == "line 1: bad number '300'");
    CHECK(!vm::assemble("jmp\n", program, error));
    CHECK(!vm::assemble("jmpz\n", program, error));
    CHECK(error == "line 1: 'jmpz' needs a number");
    CHECK(program == vm::Program{9});
    CHECK(vm::assemble("  halt ; done\n\n", program, error));
    CHECK(program == vm::Program{0x3f});
}

TEST_MAIN
