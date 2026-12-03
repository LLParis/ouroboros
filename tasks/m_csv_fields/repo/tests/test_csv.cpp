#include <string>
#include <vector>

#include "csv_record.hpp"
#include "mini_test.hpp"

using Fields = std::vector<std::string>;

TEST(plain_fields) {
    CsvRecord r("a,b,c");
    CHECK(r.ok());
    CHECK_EQ(r.size(), std::size_t(3));
    CHECK(r.field(0) == "a");
    CHECK(r.field(1) == "b");
    CHECK(r.field(2) == "c");
}

TEST(spaces_are_data) {
    CsvRecord r(" a , b ");
    CHECK(r.to_strings() == (Fields{" a ", " b "}));
}

TEST(empty_fields_between_commas) {
    CsvRecord r("x,,y");
    CHECK(r.to_strings() == (Fields{"x", "", "y"}));
    CsvRecord s(",z");
    CHECK(s.to_strings() == (Fields{"", "z"}));
}

TEST(a_quoted_field_may_hold_a_comma) {
    CsvRecord r("\"a,b\",c");
    CHECK(r.ok());
    CHECK(r.to_strings() == (Fields{"a,b", "c"}));
}

TEST(doubled_quotes_fold_into_one) {
    CsvRecord r("\"say \"\"hi\"\"\",2");
    CHECK(r.to_strings() == (Fields{"say \"hi\"", "2"}));
    CsvRecord s("\"\"\"\"");
    CHECK(s.to_strings() == (Fields{"\""}));
}

TEST(a_quoted_field_may_hold_a_line_break) {
    CsvRecord r("\"two\nlines\",z");
    CHECK(r.ok());
    CHECK(r.to_strings() == (Fields{"two\nlines", "z"}));
}

TEST(an_unclosed_quote_is_malformed) {
    CsvRecord r("\"abc");
    CHECK(!r.ok());
    CHECK_EQ(r.size(), std::size_t(0));
}

TEST(a_trailing_comma_adds_an_empty_field) {
    CsvRecord r("a,b,");
    CHECK(r.ok());
    CHECK_EQ(r.size(), std::size_t(3));
    CHECK(r.field(2).empty());
}

TEST(a_longer_record_keeps_every_field) {
    CsvRecord r("alpha,bravo,charlie,delta,echo,foxtrot,golf,hotel");
    CHECK(r.ok());
    CHECK(r.to_strings() == (Fields{"alpha", "bravo", "charlie", "delta", "echo", "foxtrot", "golf", "hotel"}));
}

TEST_MAIN

