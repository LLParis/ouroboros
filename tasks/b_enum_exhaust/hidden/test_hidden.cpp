#include <cstddef>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "parcel.hpp"

// The file's text without // and /* */ comments, so that only code is looked at.
static std::string code_of(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open " + path);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    const std::string text = buffer.str();
    std::string code;
    std::size_t i = 0;
    while (i < text.size()) {
        if (text.compare(i, 2, "//") == 0) {
            while (i < text.size() && text[i] != '\n') ++i;
        } else if (text.compare(i, 2, "/*") == 0) {
            const std::size_t end = text.find("*/", i + 2);
            i = end == std::string::npos ? text.size() : end + 2;
        } else {
            code += text[i++];
        }
    }
    return code;
}

static std::string without_spaces(const std::string& text) {
    std::string out;
    for (char c : text) {
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') out += c;
    }
    return out;
}

static bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

TEST(held_is_not_final) {
    CHECK(!is_final(Stage::Held));
    CHECK(!is_final(Stage::Sorted));
    CHECK(is_final(Stage::Delivered));
    CHECK(is_final(Stage::Returned));
}

TEST(held_goes_back_to_sorted) {
    CHECK(next_stage(Stage::Held) == Stage::Sorted);
    CHECK(next_stage(next_stage(Stage::Held)) == Stage::InTransit);
}

TEST(held_may_wait_ten_days) {
    CHECK_EQ(max_days(Stage::Held), 10);
    CHECK_EQ(max_days(Stage::Returned), 0);
    CHECK_EQ(max_days(Stage::InTransit), 5);
}

TEST(old_stages_keep_their_rules) {
    CHECK(stage_name(Stage::Sorted) == "sorted");
    CHECK(stage_name(Stage::Delivered) == "delivered");
    CHECK(stage_name(Stage::Held) == "held");
    CHECK(next_stage(Stage::Returned) == Stage::Returned);
    CHECK(next_stage(Stage::Delivered) == Stage::Delivered);
    CHECK(!is_final(Stage::Received));
    CHECK(!is_final(Stage::InTransit));
}

TEST(fragile_parcels_cost_more) {
    CHECK_EQ(postage_cents(0, true), 400);
    CHECK_EQ(postage_cents(100, true), 410);
    CHECK_EQ(postage_cents(1, true), 401);
    CHECK_EQ(postage_cents(100, false), 260);
}

TEST(postage_counts_started_ten_grams) {
    CHECK_EQ(postage_cents(1, false), 251);
    CHECK_EQ(postage_cents(10, false), 251);
    CHECK_EQ(postage_cents(11, false), 252);
    CHECK_EQ(postage_cents(995, false), 350);
}

TEST(closed_lanes_have_no_room) {
    CHECK(!has_room({}, 0));
    CHECK(!has_room({}, -1));
    CHECK(!has_room({1, 2}, -5));
    CHECK(has_room({}, 1));
    CHECK(has_room({1, 2}, 3));
    CHECK(!has_room({1, 2, 3, 4}, 3));
}

TEST(last_over_and_count_edges) {
    CHECK_EQ(last_over({900, 100, 100}, 500), 0);
    CHECK_EQ(last_over({}, 500), -1);
    CHECK_EQ(last_over({1}, 0), 0);
    CHECK_EQ(last_over({5, 9, 9, 2}, 8), 2);
    CHECK_EQ(last_over({500}, 500), -1);
    CHECK_EQ(count_at({}, Stage::Held), 0);
    CHECK_EQ(count_at({Stage::Held, Stage::Held, Stage::Sorted}, Stage::Held), 2);
}

TEST(no_warning_is_switched_off) {
    const std::string stages = code_of("../src/stages.cpp");
    const std::string tariff = code_of("../src/tariff.cpp");
    const std::string lanes = code_of("../src/lanes.cpp");
    for (const std::string& code : {stages, tariff, lanes}) {
        CHECK(!has(code, "pragma"));
        CHECK(!has(code, "maybe_unused"));
        CHECK(!has(code, "__attribute__"));
        CHECK(!has(without_spaces(code), "(void)"));
    }
    CHECK(!has(without_spaces(stages), "default:"));
}

TEST_MAIN
