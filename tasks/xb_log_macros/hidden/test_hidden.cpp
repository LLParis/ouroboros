#include <cstddef>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "parser.hpp"
#include "engine.hpp"
#include "sink.hpp"
#include "log.hpp"
#include "mini_test.hpp"

using logx::Level;

int quiet_unit_logs();
int verbose_unit_logs();

// Every test starts with no records and the threshold at its start value.
static void fresh() {
    logx::set_threshold(Level::kDebug);
    logx::clear();
}

TEST(message_is_not_evaluated_when_not_enabled) {
    fresh();
    int evaluated = 0;
    const Level before = logx::set_threshold(Level::kError);
    LOG_INFO("n=" << ++evaluated);
    LOG_WARN("n=" << ++evaluated);
    CHECK_EQ(evaluated, 0);
    LOG_ERROR("n=" << ++evaluated);
    CHECK_EQ(evaluated, 1);
    logx::set_threshold(before);
    LOG_INFO("n=" << ++evaluated);
    CHECK_EQ(evaluated, 2);
    CHECK_EQ(logx::records().size(), std::size_t(2));
    CHECK(logx::records()[1].message == "n=2");
}

TEST(names_of_the_surrounding_code_are_safe) {
    fresh();
    const std::string os = "linux";
    const int level = 7;
    const double stream = 1.5;
    const char* message = "msg";
    const std::string file = "f";
    const int line = 9;
    const bool enabled = false;
    LOG_INFO(os << " " << level << " " << stream << " " << message << " " << file << " " << line << " " << enabled);
    CHECK_EQ(logx::records().size(), std::size_t(1));
    CHECK(logx::records()[0].message == "linux 7 1.5 msg f 9 0");
    CHECK(logx::records()[0].file == "test_hidden.cpp");
    const bool condition = true;
    const Level records = Level::kWarn;
    LOG_IF(records, condition, "names " << os);
    CHECK(logx::records()[1].message == "names linux");
    CHECK(logx::records()[1].level == Level::kWarn);
}

TEST(messages_may_contain_commas) {
    fresh();
    LOG_INFO("second=" << std::pair<int, int>(3, 4).second);
    LOG_WARN("char=" << std::get<1>(std::tuple<int, char>(1, 'c')) << " and " << std::pair<int, char>{5, 'x'}.first);
    LOG_IF(Level::kError, true, "pair=" << std::pair<long, long>{8, 9}.first);
    CHECK_EQ(logx::records().size(), std::size_t(3));
    CHECK(logx::records()[0].message == "second=4");
    CHECK(logx::records()[1].message == "char=c and 5");
    CHECK(logx::records()[2].message == "pair=8");
}

TEST(base_name_is_the_last_part) {
    fresh();
    CHECK(logx::base_name("a/b/c.cpp") == "c.cpp");
    CHECK(logx::base_name("/abs/dir/x.hpp") == "x.hpp");
    CHECK(logx::base_name("plain.cpp") == "plain.cpp");
    CHECK(logx::base_name("../up/one.cpp") == "one.cpp");
    CHECK(logx::base_name("dir/") == "");
    CHECK(logx::base_name("") == "");
    logx::emit(Level::kInfo, "deep/er/path/file.cpp", 3, "m");
    CHECK_EQ(logx::records().size(), std::size_t(1));
    CHECK(logx::format(logx::records()[0]) == "INFO file.cpp:3 m");
}

TEST(files_of_other_units) {
    fresh();
    app::Engine engine(1);
    engine.step(5);
    CHECK_EQ(logx::records().size(), std::size_t(1));
    CHECK(logx::records()[0].file == "engine.cpp");
    CHECK(logx::records()[0].message == "over limit by 4");
    app::parse_number("");
    CHECK_EQ(logx::records().size(), std::size_t(2));
    CHECK(logx::records()[1].file == "parser.cpp");
    CHECK(logx::records()[1].message == "empty input");
    CHECK(logx::messages_from("engine.cpp") == std::vector<std::string>{"over limit by 4"});
    CHECK_EQ(logx::count(Level::kWarn), std::size_t(2));
    CHECK_EQ(logx::count(Level::kError), std::size_t(0));
}

TEST(log_if_between_if_and_else) {
    fresh();
    int taken_else = 0;
    for (const bool outer : {true, false}) {
        for (const bool inner : {true, false}) {
            if (outer)
                LOG_IF(Level::kInfo, inner, "outer and inner");
            else
                ++taken_else;
        }
    }
    CHECK_EQ(taken_else, 2);
    CHECK_EQ(logx::records().size(), std::size_t(1));
    CHECK(logx::records()[0].message == "outer and inner");
}

TEST(log_if_evaluates_each_part_once) {
    fresh();
    int conditions = 0;
    int messages = 0;
    int levels = 0;
    auto warn = [&levels] {
        ++levels;
        return Level::kWarn;
    };
    LOG_IF(warn(), ++conditions > 0, "m" << ++messages);
    CHECK_EQ(conditions, 1);
    CHECK_EQ(messages, 1);
    CHECK_EQ(levels, 1);
    LOG_IF(warn(), ++conditions < 0, "m" << ++messages);
    CHECK_EQ(conditions, 2);
    CHECK_EQ(messages, 1);
    const Level before = logx::set_threshold(Level::kError);
    LOG_IF(Level::kWarn, ++conditions > 0, "m" << ++messages);
    logx::set_threshold(before);
    CHECK_EQ(conditions, 3);
    CHECK_EQ(messages, 1);
    CHECK_EQ(logx::records().size(), std::size_t(1));
}

TEST(threshold_keeps_its_own_level) {
    fresh();
    CHECK(logx::set_threshold(Level::kWarn) == Level::kDebug);
    CHECK(logx::threshold() == Level::kWarn);
    CHECK(logx::enabled(Level::kWarn));
    CHECK(logx::enabled(Level::kError));
    CHECK(!logx::enabled(Level::kInfo));
    LOG_WARN("at the threshold");
    LOG_INFO("below");
    CHECK(logx::set_threshold(Level::kError) == Level::kWarn);
    LOG_ERROR("still kept");
    CHECK(logx::set_threshold(Level::kDebug) == Level::kError);
    CHECK_EQ(logx::records().size(), std::size_t(2));
    CHECK(logx::records()[0].message == "at the threshold");
    CHECK(logx::records()[1].message == "still kept");
}

TEST(statements_as_loop_and_branch_bodies) {
    fresh();
    for (int i = 0; i < 3; ++i) LOG_INFO("i=" << i);
    int n = 2;
    while (n-- > 0) LOG_WARN("n=" << n);
    for (int k = 0; k < 3; ++k) {
        if (k == 0)
            LOG_INFO("zero");
        else if (k == 1)
            LOG_IF(Level::kWarn, true, "one");
        else
            LOG_ERROR("two");
    }
    CHECK_EQ(logx::records().size(), std::size_t(8));
    CHECK(logx::records()[2].message == "i=2");
    CHECK(logx::records()[4].message == "n=0");
    CHECK(logx::records()[5].message == "zero");
    CHECK(logx::records()[6].message == "one");
    CHECK(logx::records()[7].level == Level::kError);
}

TEST(each_unit_has_its_own_minimum_level) {
    fresh();
    CHECK_EQ(quiet_unit_logs(), 1);
    CHECK_EQ(logx::records().size(), std::size_t(1));
    CHECK(logx::format(logx::records()[0]) == "ERROR unit_quiet.cpp:12 e1");
    logx::clear();
    CHECK_EQ(verbose_unit_logs(), 2);
    CHECK_EQ(logx::records().size(), std::size_t(2));
    CHECK(logx::format(logx::records()[0]) == "DEBUG unit_verbose.cpp:7 d1");
    CHECK(logx::records()[1].file == "unit_verbose.cpp");
    logx::clear();
    int evaluated = 0;
    LOG_DEBUG("d" << ++evaluated);
    LOG_IF(Level::kDebug, true, "d" << ++evaluated);
    CHECK_EQ(evaluated, 0);
    CHECK(logx::records().empty());
}

TEST(lines_are_those_of_the_statements) {
    fresh();
    const int first = __LINE__ + 1;
    LOG_INFO("one");
    LOG_WARN("two");
    LOG_IF(Level::kError,
           true,
           "three");
    CHECK_EQ(logx::records().size(), std::size_t(3));
    CHECK_EQ(logx::records()[0].line, first);
    CHECK_EQ(logx::records()[1].line, first + 1);
    CHECK(logx::records()[2].line >= first + 2);
    CHECK(logx::records()[2].line <= first + 4);
}

TEST(once_and_every_count_for_themselves) {
    fresh();
    for (int round = 0; round < 7; ++round) {
        LOG_EVERY(3, Level::kInfo, "a" << round);
        LOG_EVERY(2, Level::kInfo, "b" << round);
        LOG_ONCE(Level::kWarn, "once" << round);
        if (round % 2 == 1)
            LOG_ONCE(Level::kWarn, "odd" << round);
        else
            LOG_EVERY(1, Level::kError, "even" << round);
    }
    std::vector<std::string> messages;
    for (const logx::Record& record : logx::records()) messages.push_back(record.message);
    const std::vector<std::string> expected = {"a0", "b0",   "once0", "even0", "odd1",  "b2", "even2", "a3",
                                               "b4", "even4", "a6",   "b6",    "even6"};
    CHECK(messages == expected);
    CHECK_EQ(logx::count(Level::kWarn), std::size_t(2));
    fresh();
    int evaluated = 0;
    logx::set_threshold(Level::kError);
    for (int round = 0; round < 4; ++round) LOG_EVERY(2, Level::kInfo, "quiet" << ++evaluated);
    for (int round = 0; round < 2; ++round) LOG_ONCE(Level::kInfo, "quiet" << ++evaluated);
    logx::set_threshold(Level::kDebug);
    CHECK_EQ(evaluated, 0);
    CHECK(logx::records().empty());
    CHECK_EQ(app::audit({-4, 1, 2, 3, -5, 6}), 2);
    const std::vector<std::string> audit = {"checked 0", "first negative amount -4", "checked 4"};
    CHECK(logx::messages_from("audit.cpp") == audit);
}

TEST_MAIN
