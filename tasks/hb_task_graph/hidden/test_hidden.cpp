#include <string>
#include <vector>

#include "graph.hpp"
#include "mini_test.hpp"
#include "planner.hpp"
#include "rules.hpp"
#include "runner.hpp"

using Names = std::vector<std::string>;

std::string names_after(const Graph& graph, const std::string& name);

static const char* const kTree =
    "lib.a: x.o y.o => ar\n"
    "x.o: x.c common.h => cc x\n"
    "y.o: y.c common.h => cc y\n"
    "app: main.o lib.a => link app\n"
    "main.o: main.c common.h => cc main\n"
    "tool: tool.c => cc tool\n"
    "all: app tool docs => stamp\n"
    "docs: manual.txt => render\n";

static Stamps sources(long time) {
    Stamps stamps;
    for (const char* name : {"x.c", "y.c", "common.h", "main.c", "tool.c", "manual.txt"}) stamps[name] = time;
    return stamps;
}

static Names cycle_of(const std::string& text) {
    try {
        Graph graph(parse_rules(text));
    } catch (const CycleError& error) {
        return error.cycle();
    }
    return {};
}

TEST(order_is_the_alphabetically_first_one) {
    CHECK(Graph(parse_rules("a: z\nb:\n")).order() == (Names{"b", "z", "a"}));
    CHECK(Graph(parse_rules("m: c b\nc: z\nb: y\n")).order() == (Names{"y", "b", "z", "c", "m"}));
    const Graph tree(parse_rules(kTree));
    CHECK(tree.order() == (Names{"common.h", "main.c", "main.o", "manual.txt", "docs", "tool.c", "tool", "x.c", "x.o",
                                 "y.c", "y.o", "lib.a", "app", "all"}));
}

TEST(order_for_keeps_to_the_goal_and_the_rule) {
    const Graph tree(parse_rules(kTree));
    CHECK(tree.order_for("app") ==
          (Names{"common.h", "main.c", "main.o", "x.c", "x.o", "y.c", "y.o", "lib.a", "app"}));
    CHECK(tree.order_for("lib.a") == (Names{"common.h", "x.c", "x.o", "y.c", "y.o", "lib.a"}));
    CHECK(Graph(parse_rules("top: zeta alpha\nzeta: beta\n")).order_for("top") ==
          (Names{"alpha", "beta", "zeta", "top"}));
    bool threw = false;
    try {
        tree.order_for("nothing");
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(a_cycle_is_named_from_its_smallest_member) {
    CHECK(cycle_of("a: m\nm: z\nz: k\nk: m\n") == (Names{"k", "m", "z"}));
    CHECK(cycle_of("p: q\nq: r\nr: p\n") == (Names{"p", "q", "r"}));
    CHECK(cycle_of("b: d\nd: c\nc: b\na: b\n") == (Names{"b", "d", "c"}));
    CHECK(cycle_of("a: b\nb: c\n").empty());
}

TEST(self_dependency_and_double_rules) {
    CHECK(cycle_of("solo: solo\n") == Names{"solo"});
    CHECK(cycle_of("first: second\nsecond: second other\n") == Names{"second"});
    bool threw = false;
    try {
        Graph graph(parse_rules("a: b\nc: d\na: e\n"));
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(dependents_and_direct_dependencies) {
    const Graph tree(parse_rules(kTree));
    CHECK(tree.dependents("common.h") == (Names{"all", "app", "lib.a", "main.o", "x.o", "y.o"}));
    CHECK(tree.dependents("all").empty());
    CHECK(names_after(tree, "lib.a") == "x.o;y.o;all+app");
    CHECK(names_after(tree, "x.c") == "all+app+lib.a+x.o");
}

TEST(equal_times_are_up_to_date) {
    const Graph tree(parse_rules(kTree));
    Stamps stamps = sources(7);
    for (const char* name : {"x.o", "y.o", "main.o", "lib.a", "app", "tool", "docs", "all"}) stamps[name] = 7;
    CHECK(plan(tree, stamps, "all").empty());
    stamps["common.h"] = 8;
    CHECK(plan(tree, stamps, "tool").empty());
    CHECK(plan(tree, stamps, "x.o") == Names{"x.o"});
}

TEST(staleness_spreads_to_everything_above) {
    const Graph tree(parse_rules(kTree));
    Stamps stamps = sources(1);
    long time = 10;
    for (const char* name : {"x.o", "y.o", "main.o", "lib.a", "app", "tool", "docs", "all"}) stamps[name] = time++;
    CHECK(plan(tree, stamps, "all").empty());
    stamps["x.c"] = 100;
    CHECK(plan(tree, stamps, "all") == (Names{"x.o", "lib.a", "app", "all"}));
    stamps.erase("docs");
    CHECK(plan(tree, stamps, "all") == (Names{"docs", "x.o", "lib.a", "app", "all"}));
    CHECK(plan(tree, stamps, "tool").empty());
}

TEST(only_the_goal_matters) {
    const Graph tree(parse_rules(kTree));
    Stamps stamps = sources(1);
    stamps.erase("manual.txt");
    CHECK(plan(tree, stamps, "tool") == Names{"tool"});
    CHECK(plan(tree, stamps, "lib.a") == (Names{"x.o", "y.o", "lib.a"}));
    std::string missing;
    try {
        plan(tree, stamps, "all");
    } catch (const MissingSource& error) {
        missing = error.name();
    }
    CHECK(missing == "manual.txt");
}

TEST(a_failure_skips_what_depends_on_it_and_nothing_else) {
    const Graph tree(parse_rules(kTree));
    Stamps stamps = sources(1);
    Names attempted;
    const Report report = run(tree, stamps, "all", [&](const Rule& rule) {
        attempted.push_back(rule.target);
        return rule.target != "x.o";
    }, 10);
    CHECK(report.failed == Names{"x.o"});
    CHECK(report.built == (Names{"main.o", "docs", "tool", "y.o"}));
    CHECK(report.skipped == (Names{"lib.a", "app", "all"}));
    CHECK(attempted == (Names{"main.o", "docs", "tool", "x.o", "y.o"}));
    CHECK(describe(report) == "built: main.o docs tool y.o; failed: x.o; skipped: lib.a app all");
    CHECK(stamps.count("x.o") == 0);
    CHECK(stamps.count("app") == 0);
}

TEST(failed_and_skipped_targets_keep_their_times) {
    const Graph tree(parse_rules(kTree));
    Stamps stamps = sources(50);
    for (const char* name : {"x.o", "y.o", "main.o", "lib.a", "app", "tool", "docs", "all"}) stamps[name] = 20;
    const Report report = run(tree, stamps, "all", [](const Rule& rule) {
        return rule.target != "lib.a" && rule.target != "tool";
    }, 60);
    CHECK(report.failed == (Names{"tool", "lib.a"}));
    CHECK(report.skipped == (Names{"app", "all"}));
    CHECK_EQ(stamps.at("lib.a"), 20L);
    CHECK_EQ(stamps.at("tool"), 20L);
    CHECK_EQ(stamps.at("all"), 20L);
    CHECK_EQ(stamps.at("main.o"), 60L);
    CHECK_EQ(stamps.at("docs"), 61L);
    CHECK_EQ(stamps.at("x.o"), 62L);
    CHECK_EQ(stamps.at("y.o"), 63L);
}

TEST(a_target_is_never_older_than_its_dependencies) {
    const Graph tree(parse_rules(kTree));
    Stamps stamps = sources(500);
    stamps["tool.c"] = 3;
    const Report report = run(tree, stamps, "all", [](const Rule&) { return true; }, 10);
    CHECK(report.failed.empty());
    CHECK_EQ(stamps.at("main.o"), 500L);
    CHECK_EQ(stamps.at("tool"), 12L);
    CHECK_EQ(stamps.at("all"), 500L);
    CHECK(plan(tree, stamps, "all").empty());
    CHECK(run(tree, stamps, "all", [](const Rule&) { return true; }, 11).built.empty());
}

TEST(a_touched_source_rebuilds_its_chain_only) {
    const Graph tree(parse_rules(kTree));
    Stamps stamps = sources(1);
    run(tree, stamps, "all", [](const Rule&) { return true; }, 10);
    stamps["y.c"] = 40;
    Names actions;
    const Report report = run(tree, stamps, "all", [&](const Rule& rule) {
        actions.push_back(rule.action);
        return true;
    }, 41);
    CHECK(actions == (Names{"cc y", "ar", "link app", "stamp"}));
    CHECK(report.built == (Names{"y.o", "lib.a", "app", "all"}));
    CHECK_EQ(stamps.at("all"), 44L);
    CHECK(plan(tree, stamps, "all").empty());
}

TEST_MAIN
