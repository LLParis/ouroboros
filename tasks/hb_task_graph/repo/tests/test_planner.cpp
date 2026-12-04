#include <algorithm>
#include <string>
#include <vector>

#include "graph.hpp"
#include "mini_test.hpp"
#include "planner.hpp"
#include "rules.hpp"
#include "runner.hpp"

using Names = std::vector<std::string>;

static const char* const kProject =
    "# a small program\n"
    "a.o: a.c => cc a\n"
    "b.o: b.c => cc b\n"
    "\n"
    "prog: a.o b.o => link\n";

static bool contains(const Names& names, const std::string& name) {
    return std::find(names.begin(), names.end(), name) != names.end();
}

TEST(rules_are_parsed) {
    const std::vector<Rule> rules = parse_rules(kProject);
    CHECK_EQ(rules.size(), std::size_t(3));
    CHECK(rules[2].target == "prog");
    CHECK(rules[2].deps == (Names{"a.o", "b.o"}));
    CHECK(rules[2].action == "link");
    bool threw = false;
    try {
        parse_rules("a.o: a.c\nno colon here\n");
    } catch (const RuleError& error) {
        threw = error.line() == 2;
    }
    CHECK(threw);
}

TEST(sources_are_nodes) {
    const Graph graph(parse_rules(kProject));
    CHECK(graph.has("a.c"));
    CHECK(graph.is_source("b.c"));
    CHECK(graph.has("prog"));
    CHECK(!graph.is_source("prog"));
    CHECK(!graph.has("c.c"));
    CHECK(graph.rule("a.o").action == "cc a");
}

TEST(order_puts_dependencies_first) {
    const Graph graph(parse_rules(kProject));
    CHECK(graph.order() == (Names{"a.c", "a.o", "b.c", "b.o", "prog"}));
    CHECK(join(graph.order(), ",") == "a.c,a.o,b.c,b.o,prog");
}

TEST(order_for_a_goal) {
    const Graph graph(parse_rules(kProject));
    CHECK(graph.order_for("a.o") == (Names{"a.c", "a.o"}));
    CHECK(graph.order_for("b.c") == Names{"b.c"});
    CHECK(graph.dependents("a.c") == (Names{"a.o", "prog"}));
}

TEST(a_cycle_is_refused) {
    bool threw = false;
    try {
        Graph graph(parse_rules("a: b\nb: a\n"));
    } catch (const CycleError& error) {
        threw = error.cycle().size() == 2;
    }
    CHECK(threw);
}

TEST(a_first_build_plans_every_target) {
    const Graph graph(parse_rules(kProject));
    const Stamps stamps = {{"a.c", 1}, {"b.c", 2}};
    CHECK(plan(graph, stamps, "prog") == (Names{"a.o", "b.o", "prog"}));
    CHECK(plan(graph, stamps, "b.o") == Names{"b.o"});
    bool threw = false;
    try {
        plan(graph, Stamps{{"a.c", 1}}, "prog");
    } catch (const MissingSource& error) {
        threw = error.name() == "b.c";
    }
    CHECK(threw);
}

TEST(an_up_to_date_tree_plans_nothing) {
    const Graph graph(parse_rules(kProject));
    Stamps stamps = {{"a.c", 1}, {"b.c", 1}, {"a.o", 5}, {"b.o", 6}, {"prog", 9}};
    CHECK(plan(graph, stamps, "prog").empty());
    stamps["a.c"] = 20;
    const Names todo = plan(graph, stamps, "prog");
    CHECK(contains(todo, "a.o"));
    CHECK(!contains(todo, "b.o"));
}

TEST(run_builds_in_plan_order) {
    const Graph graph(parse_rules(kProject));
    Stamps stamps = {{"a.c", 1}, {"b.c", 2}};
    Names actions;
    const Report report = run(graph, stamps, "prog", [&](const Rule& rule) {
        actions.push_back(rule.action);
        return true;
    }, 100);
    CHECK(actions == (Names{"cc a", "cc b", "link"}));
    CHECK(report.built == (Names{"a.o", "b.o", "prog"}));
    CHECK(describe(report) == "built: a.o b.o prog; failed: -; skipped: -");
    CHECK_EQ(stamps.at("a.o"), 100L);
    CHECK_EQ(stamps.at("prog"), 102L);
    CHECK(plan(graph, stamps, "prog").empty());
}

TEST(a_failed_action_is_reported) {
    const Graph graph(parse_rules(kProject));
    Stamps stamps = {{"a.c", 1}, {"b.c", 2}};
    const Report report = run(graph, stamps, "prog", [](const Rule& rule) { return rule.action != "link"; }, 50);
    CHECK(report.built == (Names{"a.o", "b.o"}));
    CHECK(report.failed == Names{"prog"});
    CHECK(stamps.count("prog") == 0);
    CHECK(plan(graph, stamps, "prog") == Names{"prog"});
}

TEST_MAIN
