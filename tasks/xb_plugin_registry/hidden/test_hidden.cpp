#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "client_filters.hpp"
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
std::unique_ptr<flt::Filter> make_shout() { return std::make_unique<client::Shout>(); }
}  // namespace

TEST(registry_is_usable_during_startup) {
    CHECK_EQ(client::seen_at_startup(), std::size_t(8));
    CHECK_EQ(client::seen_at_startup_elsewhere(), std::size_t(12));
    CHECK_EQ(flt::registry().size(), std::size_t(12));
}

TEST(macro_takes_qualified_and_repeated_types) {
    CHECK(flt::registry().create("shout")->apply("hey") == "hey!");
    CHECK(flt::registry().create("yell")->apply("hey") == "hey!");
    CHECK(flt::registry().create("mirror")->apply("ab") == "abba");
    CHECK(flt::registry().find("echo-2") != nullptr);
    CHECK(flt::registry().find("echo-2")->name == "echo-2");
    CHECK_EQ(flt::registry().find("yell")->priority, 4);
}

TEST(refused_registration_is_counted_program_wide) {
    CHECK_EQ(flt::registration_conflicts(), 1);
    CHECK_EQ(client::conflicts_seen_by_client(), 1);
    CHECK_EQ(flt::registry().find("upper")->priority, 50);
    CHECK(flt::registry().create("upper")->apply("ab") == "AB");
}

TEST(names_ignore_case) {
    CHECK(flt::registry().find("UPPER") != nullptr);
    CHECK(flt::registry().find("Trim") == flt::registry().find("trim"));
    CHECK(flt::registry().create("ReVeRsE")->apply("abc") == "cba");
    flt::Registry local;
    CHECK(local.add("Dash", 1, make_dash));
    CHECK(!local.add("dASH", 2, make_dash));
    CHECK(local.find("dash") != nullptr);
    CHECK(local.find("DASH")->name == "dash");
    CHECK(local.names() == std::vector<std::string>{"dash"});
    CHECK(local.remove("DaSh"));
    CHECK_EQ(local.size(), std::size_t(0));
}

TEST(equal_priorities_come_in_name_order) {
    flt::Registry local;
    local.add("pear", 5, make_dash);
    local.add("apple", 5, make_dash);
    local.add("zest", 9, make_dash);
    local.add("Fig", 5, make_dash);
    local.add("kiwi", -1, make_dash);
    const std::vector<std::string> expected = {"zest", "apple", "fig", "pear", "kiwi"};
    CHECK(local.names() == expected);
    CHECK_EQ(local.size(), std::size_t(5));
}

TEST(names_with_other_characters_are_refused) {
    flt::Registry local;
    CHECK(!local.add("a b", 1, make_dash));
    CHECK(!local.add("a|b", 1, make_dash));
    CHECK(!local.add(" pad", 1, make_dash));
    CHECK(!local.add("dot.dot", 1, make_dash));
    CHECK(local.add("ok_name-2", 1, make_dash));
    CHECK_EQ(local.size(), std::size_t(1));
}

TEST(entry_pointers_stay_good) {
    flt::Registry local;
    local.add("first", 1, make_dash);
    const flt::Entry* first = local.find("first");
    for (int i = 0; i < 200; ++i) local.add("n" + std::to_string(i), i, make_shout);
    local.remove("n7");
    CHECK(local.find("first") == first);
    CHECK(first->name == "first");
    CHECK(first->make()->apply("x") == "-x-");
    CHECK(local.add("n7", 1, make_dash));
    CHECK_EQ(local.size(), std::size_t(201));
}

TEST(failed_parse_changes_nothing) {
    flt::Pipeline pipeline;
    CHECK(pipeline.parse("trim|upper"));
    CHECK(!pipeline.parse("lower|reverse|nope"));
    CHECK_EQ(pipeline.size(), std::size_t(2));
    CHECK(pipeline.describe() == "trim | upper");
    CHECK(pipeline.apply(" ab ") == "AB");
    CHECK(!pipeline.parse("reverse||lower"));
    CHECK(!pipeline.parse("reverse|"));
    CHECK(!pipeline.parse("|reverse"));
    CHECK(!pipeline.parse("re verse"));
    CHECK(pipeline.describe() == "trim | upper");
    CHECK(pipeline.apply(" ab ") == "AB");
}

TEST(describe_gives_canonical_names) {
    flt::Pipeline pipeline;
    CHECK(pipeline.parse("  TRIM |Upper\t|\tECHO-2"));
    CHECK(pipeline.describe() == "trim | upper | echo-2");
    CHECK(pipeline.apply(" ab") == "ABBA");
}

TEST(blank_specs_give_the_empty_pipeline) {
    flt::Pipeline pipeline;
    CHECK(pipeline.parse("upper"));
    CHECK(pipeline.parse(""));
    CHECK_EQ(pipeline.size(), std::size_t(0));
    CHECK(pipeline.describe() == "");
    CHECK(pipeline.apply("Same") == "Same");
    CHECK(pipeline.parse("lower"));
    CHECK(pipeline.parse(" \t  "));
    CHECK_EQ(pipeline.size(), std::size_t(0));
    CHECK(pipeline.apply("Same") == "Same");
}

TEST(parse_replaces_earlier_stages) {
    flt::Pipeline pipeline;
    CHECK(pipeline.parse("upper|reverse"));
    CHECK(pipeline.parse("lower"));
    CHECK_EQ(pipeline.size(), std::size_t(1));
    CHECK(pipeline.describe() == "lower");
    CHECK(pipeline.apply("AbC") == "abc");
}

TEST(pipeline_outlives_registry_changes) {
    CHECK(flt::registry().add("Temp-Dash", 1, make_dash));
    flt::Pipeline pipeline;
    CHECK(pipeline.parse("temp-dash|upper"));
    CHECK(flt::registry().remove("temp-dash"));
    CHECK(pipeline.apply("a") == "-A-");
    CHECK(pipeline.describe() == "temp-dash | upper");
    CHECK(flt::registry().add("temp-dash", 1, make_shout));
    CHECK(pipeline.apply("a") == "-A-");
    CHECK(flt::registry().remove("TEMP-DASH"));
    CHECK(!pipeline.parse("temp-dash"));
    CHECK_EQ(pipeline.size(), std::size_t(2));
}

TEST_MAIN
