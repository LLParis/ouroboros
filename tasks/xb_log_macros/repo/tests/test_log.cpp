#include <cstddef>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "log.hpp"
#include "sink.hpp"
#include "engine.hpp"
#include "parser.hpp"

using logx::Level;

TEST(record_has_level_file_and_line) {
    logx::clear();
    const int line = __LINE__ + 1;
    LOG_INFO("hello");
    CHECK_EQ(logx::records().size(), std::size_t(1));
    const logx::Record& record = logx::records().back();
    CHECK(record.level == Level::kInfo);
    CHECK(record.file == "test_log.cpp");
    CHECK_EQ(record.line, line);
    CHECK(record.message == "hello");
}

TEST(message_is_streamed) {
    logx::clear();
    const int a = 1;
    LOG_WARN("a=" << a << " b=" << 2.5);
    CHECK(logx::records().back().message == "a=1 b=2.5");
}

TEST(format_of_a_record) {
    const logx::Record record{Level::kWarn, "engine.cpp", 17, "over limit by 3"};
    CHECK(logx::format(record) == "WARN engine.cpp:17 over limit by 3");
    CHECK(std::string(logx::level_name(Level::kError)) == "ERROR");
    CHECK(std::string(logx::level_name(Level::kDebug)) == "DEBUG");
}

TEST(statements_in_if_and_else) {
    logx::clear();
    for (const bool flag : {true, false}) {
        if (flag)
            LOG_INFO("yes");
        else
            LOG_ERROR("no");
    }
    CHECK_EQ(logx::records().size(), std::size_t(2));
    CHECK(logx::records()[0].message == "yes");
    CHECK(logx::records()[1].level == Level::kError);
}

TEST(threshold_drops_lower_levels) {
    logx::clear();
    logx::set_threshold(Level::kWarn);
    LOG_INFO("dropped");
    LOG_ERROR("kept");
    logx::set_threshold(Level::kDebug);
    CHECK_EQ(logx::records().size(), std::size_t(1));
    CHECK(logx::records()[0].message == "kept");
}

TEST(debug_is_left_out_by_default) {
    logx::clear();
    int evaluated = 0;
    LOG_DEBUG("n=" << ++evaluated);
    CHECK_EQ(evaluated, 0);
    CHECK(logx::records().empty());
}

TEST(parser_records) {
    logx::clear();
    CHECK_EQ(app::parse_number("42"), 42);
    CHECK_EQ(logx::records().size(), std::size_t(1));
    CHECK(logx::records()[0].message == "number 42");
    CHECK(logx::records()[0].file == "parser.cpp");
    CHECK_EQ(app::parse_number("4x"), 0);
    CHECK(logx::records()[1].level == Level::kWarn);
    CHECK(logx::records()[1].message == "bad character 'x' in 4x");
}

TEST(engine_keeps_warnings_and_errors_only) {
    logx::clear();
    app::Engine engine(10);
    CHECK_EQ(engine.step(4), 4);
    CHECK(logx::records().empty());
    CHECK_EQ(engine.step(-1), 4);
    CHECK_EQ(engine.step(9), 13);
    CHECK_EQ(logx::records().size(), std::size_t(2));
    CHECK(logx::records()[0].level == Level::kError);
    CHECK(logx::records()[0].message == "negative load -1");
    CHECK(logx::records()[1].message == "over limit by 3");
}

TEST(sum_with_log_if) {
    logx::clear();
    CHECK_EQ(app::sum_numbers({"600", "500"}), 1100);
    CHECK_EQ(logx::records().size(), std::size_t(3));
    CHECK(logx::records()[2].message == "large sum 1100");
    logx::clear();
    CHECK_EQ(app::sum_numbers({"1", "2"}), 3);
    CHECK_EQ(logx::records().size(), std::size_t(2));
    CHECK_EQ(logx::count(Level::kInfo), std::size_t(2));
    logx::clear();
    CHECK_EQ(app::audit({5, -1, 7, -2, 0, 3, 4, 8, -9, 1}), 3);
    const std::vector<std::string> expected = {"checked 0", "first negative amount -1", "checked 4", "checked 8"};
    CHECK(logx::messages_from("audit.cpp") == expected);
}

TEST_MAIN
