#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "csv_record.hpp"
#include "mini_test.hpp"

using Fields = std::vector<std::string>;

static bool malformed(const std::string& line) {
    CsvRecord r(line);
    return !r.ok() && r.size() == 0 && r.to_strings().empty();
}

static bool field_throws(const CsvRecord& r, std::size_t i) {
    try {
        r.field(i);
    } catch (const std::out_of_range&) {
        return true;
    }
    return false;
}

TEST(the_empty_line_has_one_empty_field) {
    CsvRecord empty("");
    CHECK(empty.ok());
    CHECK_EQ(empty.size(), std::size_t(1));
    CHECK(empty.field(0).empty());
    CHECK(CsvRecord(",").to_strings() == (Fields{"", ""}));
    CHECK(CsvRecord(",,,").to_strings() == (Fields{"", "", "", ""}));
    CHECK(CsvRecord("a,,").to_strings() == (Fields{"a", "", ""}));
    CHECK(CsvRecord("\"\"").to_strings() == (Fields{""}));
    CHECK(CsvRecord("\"\",\"\"").to_strings() == (Fields{"", ""}));
    CHECK(CsvRecord("\"\",").to_strings() == (Fields{"", ""}));
}

TEST(text_after_a_closing_quote_is_malformed) {
    CHECK(malformed("\"a\"b,c"));
    CHECK(malformed("\"a\" ,b"));
    CHECK(malformed("x,\"a\"y"));
    CHECK(malformed("\"a\"\""));
    CHECK(malformed("\"a\"\r"));
    CHECK(CsvRecord("\"a\"\"b\"").to_strings() == (Fields{"a\"b"}));
    CHECK(CsvRecord("\"a\",b").to_strings() == (Fields{"a", "b"}));
}

TEST(a_quote_in_an_unquoted_field_is_malformed) {
    CHECK(malformed("ab\"c"));
    CHECK(malformed("a,b\""));
    CHECK(malformed(" \"a\""));
    CHECK(malformed("a\"\"b"));
    CHECK(malformed("a,\"b\",c\""));
    CHECK(malformed("a,\"b"));
    CHECK(!malformed("a,\"b\""));
}

TEST(line_endings) {
    CHECK(CsvRecord("a,b\n").to_strings() == (Fields{"a", "b"}));
    CHECK(CsvRecord("a,b\r\n").to_strings() == (Fields{"a", "b"}));
    CHECK(CsvRecord("\r\n").to_strings() == (Fields{""}));
    CHECK(CsvRecord("\n").to_strings() == (Fields{""}));
    CHECK(CsvRecord("a,\n").to_strings() == (Fields{"a", ""}));
    CHECK(CsvRecord("\"x\r\ny\"\r\n").to_strings() == (Fields{"x\r\ny"}));
    CHECK(CsvRecord("\"x\n\"").to_strings() == (Fields{"x\n"}));
    CHECK(malformed("a\nb"));
    CHECK(malformed("a\rb"));
    CHECK(malformed("a,b\r"));
    CHECK(malformed("a,b\n\n"));
    CHECK(malformed("a,b\r\r\n"));
    CHECK(malformed("\"a\n"));
}

static const char* const kLong =
    "first-field-of-some-length,\"second, with a comma\",third-field-here,,\"a \"\"quoted\"\" word\",last";

static bool is_long_record(const CsvRecord& r) {
    return r.ok() && r.to_strings() == Fields{"first-field-of-some-length", "second, with a comma", "third-field-here",
                                              "", "a \"quoted\" word", "last"};
}

TEST(fields_do_not_depend_on_the_source_line) {
    auto line = std::make_unique<std::string>(kLong);
    CsvRecord r(*line);
    line->assign(line->size(), '#');
    line.reset();
    CHECK(is_long_record(r));
    CHECK(r.field(1) == "second, with a comma");
    CsvRecord from_temporary(std::string("k,") + std::string(40, 'v'));
    CHECK(from_temporary.field(1) == std::string(40, 'v'));
}

TEST(copies_are_independent) {
    auto original = std::make_unique<CsvRecord>(kLong);
    CsvRecord copy = *original;
    original.reset();
    CHECK(is_long_record(copy));
    auto small = std::make_unique<CsvRecord>("a,b");
    CsvRecord tiny = *small;
    small.reset();
    CHECK(tiny.to_strings() == (Fields{"a", "b"}));
    CsvRecord target("x");
    {
        CsvRecord source(kLong);
        target = source;
    }
    CHECK(is_long_record(target));
    auto donor = std::make_unique<CsvRecord>(kLong);
    CsvRecord taken = std::move(*donor);
    donor.reset();
    CHECK(is_long_record(taken));
    std::vector<CsvRecord> many;
    for (int i = 0; i < 40; ++i) many.emplace_back("row-" + std::to_string(i) + ",value");
    for (int i = 0; i < 40; ++i) CHECK(many[i].field(0) == "row-" + std::to_string(i));
}

TEST(the_field_index_is_checked) {
    CsvRecord r("a,b");
    CHECK(field_throws(r, 2));
    CHECK(field_throws(r, SIZE_MAX));
    CHECK(!field_throws(r, 1));
    CsvRecord bad("\"open");
    CHECK(!bad.ok());
    CHECK(field_throws(bad, 0));
    CHECK(bad.to_strings().empty());
}

TEST(many_fields_and_long_fields) {
    std::string line;
    for (int i = 0; i < 500; ++i) line += (i ? "," : "") + std::string("f") + std::to_string(i);
    CsvRecord wide(line);
    CHECK_EQ(wide.size(), std::size_t(500));
    for (int i = 0; i < 500; ++i) CHECK(wide.field(i) == "f" + std::to_string(i));
    std::string body, quoted = "\"";
    for (int i = 0; i < 1500; ++i) {
        const char c = "x,\"\n"[i % 4];
        body += c;
        quoted += c;
        if (c == '"') quoted += c;
    }
    quoted += "\",tail\r\n";
    CsvRecord deep(quoted);
    CHECK(deep.ok());
    CHECK_EQ(deep.size(), std::size_t(2));
    CHECK(deep.field(0) == body);
    CHECK(deep.field(1) == "tail");
}

static std::optional<Fields> plain_parse(std::string s) {
    if (!s.empty() && s.back() == '\n') {
        s.pop_back();
        if (!s.empty() && s.back() == '\r') s.pop_back();
    }
    Fields out;
    std::size_t i = 0;
    for (;;) {
        std::string f;
        if (i < s.size() && s[i] == '"') {
            ++i;
            for (;;) {
                if (i == s.size()) return std::nullopt;
                if (s[i] == '"') {
                    if (i + 1 < s.size() && s[i + 1] == '"') {
                        f += '"';
                        i += 2;
                        continue;
                    }
                    ++i;
                    break;
                }
                f += s[i++];
            }
            if (i < s.size() && s[i] != ',') return std::nullopt;
        } else {
            while (i < s.size() && s[i] != ',') {
                if (s[i] == '"' || s[i] == '\r' || s[i] == '\n') return std::nullopt;
                f += s[i++];
            }
        }
        out.push_back(f);
        if (i == s.size()) return out;
        ++i;
    }
}

TEST(random_lines_match_a_reference) {
    const char letters[] = {'a', 'b', ',', '"', '"', '\n', '\r', ' ', ','};
    std::mt19937 gen(4180);
    for (int round = 0; round < 40000; ++round) {
        std::string line;
        for (unsigned n = gen() % 12; n > 0; --n) line += letters[gen() % 9];
        std::optional<Fields> want = plain_parse(line);
        CsvRecord r(line);
        CHECK_EQ(r.ok(), want.has_value());
        if (want) CHECK(r.to_strings() == *want);
        else CHECK_EQ(r.size(), std::size_t(0));
    }
    for (int round = 0; round < 4000; ++round) {
        Fields fields(1 + gen() % 6);
        std::string line;
        for (std::size_t k = 0; k < fields.size(); ++k) {
            for (unsigned n = gen() % 9; n > 0; --n) fields[k] += letters[gen() % 9];
            bool quote = fields[k].find_first_of(",\"\r\n") != std::string::npos || gen() % 4 == 0;
            if (k > 0) line += ',';
            if (quote) line += '"';
            for (char c : fields[k]) {
                line += c;
                if (c == '"') line += c;
            }
            if (quote) line += '"';
        }
        if (round % 3 == 1) line += "\n";
        if (round % 3 == 2) line += "\r\n";
        CsvRecord r(line);
        CHECK(r.ok());
        CHECK(r.to_strings() == fields);
    }
}

TEST_MAIN
