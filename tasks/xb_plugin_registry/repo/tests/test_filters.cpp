#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "pipeline.hpp"
#include "register.hpp"
#include "registry.hpp"

namespace {
class Dash : public flt::Filter {
public:
    std::string apply(const std::string& text) const override { return "-" + text + "-"; }
};
std::unique_ptr<flt::Filter> make_dash() { return std::make_unique<Dash>(); }
}  // namespace

TEST(builtins_are_registered) {
    CHECK_EQ(flt::registry().size(), std::size_t(8));
    CHECK(flt::registry().find("upper") != nullptr);
    CHECK(flt::registry().find("reverse") != nullptr);
    CHECK(flt::registry().find("missing") == nullptr);
    CHECK_EQ(flt::registry().find("trim")->priority, 90);
}

TEST(names_come_by_priority) {
    const std::vector<std::string> expected = {"trim", "squeeze", "dedupe", "upper",
                                               "lower", "title", "reverse", "rot13"};
    CHECK(flt::registry().names() == expected);
}

TEST(create_makes_working_filters) {
    CHECK(flt::registry().create("upper")->apply("abC d") == "ABC D");
    CHECK(flt::registry().create("title")->apply("hello wORLD") == "Hello World");
    CHECK(flt::registry().create("squeeze")->apply("a   b  c") == "a b c");
    CHECK(flt::registry().create("rot13")->apply("Hello, World") == "Uryyb, Jbeyq");
    CHECK(flt::registry().create("dedupe")->apply("aabbbc a") == "abc a");
    CHECK(flt::registry().create("missing") == nullptr);
}

TEST(add_refuses_what_it_must) {
    flt::Registry local;
    CHECK(local.add("dash", 1, make_dash));
    CHECK(!local.add("dash", 2, make_dash));
    CHECK(!local.add("", 1, make_dash));
    CHECK(!local.add("other", 1, nullptr));
    CHECK_EQ(local.size(), std::size_t(1));
    CHECK_EQ(local.find("dash")->priority, 1);
}

TEST(remove_takes_an_entry_out) {
    flt::Registry local;
    local.add("dash", 1, make_dash);
    local.add("dot", 2, make_dash);
    CHECK(local.remove("dash"));
    CHECK(!local.remove("dash"));
    CHECK(local.find("dash") == nullptr);
    CHECK_EQ(local.size(), std::size_t(1));
}

TEST(pipeline_runs_stages_in_order) {
    flt::Pipeline pipeline;
    CHECK(pipeline.parse("trim|upper|reverse"));
    CHECK_EQ(pipeline.size(), std::size_t(3));
    CHECK(pipeline.apply("  abc ") == "CBA");
}

TEST(pipeline_refuses_unknown_stage) {
    flt::Pipeline pipeline;
    CHECK(!pipeline.parse("nope|upper"));
    CHECK_EQ(pipeline.size(), std::size_t(0));
    CHECK(pipeline.apply("same") == "same");
}

TEST(pipeline_describes_itself) {
    flt::Pipeline pipeline;
    CHECK(pipeline.describe() == "");
    CHECK(pipeline.parse(" trim |  squeeze"));
    CHECK(pipeline.describe() == "trim | squeeze");
}

TEST(startup_had_no_conflicts) { CHECK_EQ(flt::registration_conflicts(), 0); }

TEST_MAIN
