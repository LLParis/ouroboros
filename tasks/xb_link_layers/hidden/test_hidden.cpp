#include <cstddef>
#include <string>
#include <vector>

#include "query.hpp"
#include "store.hpp"
#include "base.hpp"
#include "mini_test.hpp"

using kv::Store;

TEST(key_length_limit_is_exact) {
    Store store;
    CHECK(store.put("exactly12chr", "x"));
    CHECK(!store.put("exactly13char", "x"));
    CHECK(store.put("k", "x"));
    CHECK_EQ(store.size(), std::size_t(2));
    CHECK(kv::key_ok("exactly12chr"));
    CHECK(!kv::key_ok("exactly13char"));
    CHECK_EQ(Store::max_key(), 12);
    CHECK_EQ(kv::built_max_key(), 12);
}

TEST(key_characters) {
    Store store;
    CHECK(store.put("ok.key_1-x", "x"));
    CHECK(!store.put("Bad", "x"));
    CHECK(!store.put("a b", "x"));
    CHECK(!store.put("a,b", "x"));
    CHECK(!store.put("k\n", "x"));
    CHECK_EQ(store.size(), std::size_t(1));
}

TEST(refused_put_changes_nothing) {
    Store store;
    store.put("a", "1");
    CHECK(!store.put("NOT OK", "2"));
    CHECK(!store.put("", "2"));
    CHECK(!store.put("thirteen-char", "2"));
    CHECK_EQ(store.revision(), 1L);
    CHECK(store.snapshot() == "{\"a\":\"1\"}");
}

TEST(revision_counts_changes_only) {
    Store store;
    CHECK(store.put("a", "1"));
    CHECK(store.put("a", "1"));
    CHECK(store.put("a", "  1\t"));
    CHECK_EQ(store.revision(), 1L);
    CHECK(store.put("a", "2"));
    CHECK_EQ(store.revision(), 2L);
    CHECK(!store.erase("missing"));
    CHECK_EQ(store.revision(), 2L);
    CHECK(store.erase("a"));
    CHECK_EQ(store.revision(), 3L);
    CHECK(store.put("a", "2"));
    CHECK_EQ(store.revision(), 4L);
    CHECK(store.put("b", ""));
    CHECK(store.put("b", "   "));
    CHECK_EQ(store.revision(), 5L);
}

TEST(key_range_stops_before_last) {
    Store store;
    for (const char* key : {"a", "b", "c", "d", "e"}) store.put(key, "v");
    CHECK(kv::key_range(store, "b", "d") == (std::vector<std::string>{"b", "c"}));
    CHECK(kv::key_range(store, "a", "a").empty());
    CHECK(kv::key_range(store, "d", "b").empty());
    CHECK(kv::key_range(store, "", "b") == (std::vector<std::string>{"a"}));
    CHECK(kv::key_range(store, "e", "f") == (std::vector<std::string>{"e"}));
    CHECK(kv::key_range(store, "c", "e") == (std::vector<std::string>{"c", "d"}));
}

TEST(prefix_edge_cases) {
    Store store;
    for (const char* key : {"ab", "a", "b", "abc"}) store.put(key, key);
    CHECK(kv::keys_with_prefix(store, "") == (std::vector<std::string>{"a", "ab", "abc", "b"}));
    CHECK(kv::keys_with_prefix(store, "ab") == (std::vector<std::string>{"ab", "abc"}));
    CHECK(kv::keys_with_prefix(store, "abcd").empty());
    CHECK_EQ(kv::count_value(store, "ab"), std::size_t(1));
    CHECK_EQ(kv::count_value(store, "zz"), std::size_t(0));
}

TEST(every_exporter_is_present) {
    CHECK(kv::exporter_names() == (std::vector<std::string>{"csv", "json"}));
    CHECK(kv::find_exporter("csv") != nullptr);
    CHECK(!kv::register_exporter("csv", kv::find_exporter("json")));
    CHECK(kv::default_format() == "json");
    Store store;
    store.put("k", "v");
    CHECK(store.snapshot("csv") == "k,v\n");
    CHECK(store.snapshot("") == "{\"k\":\"v\"}");
    CHECK(store.snapshot("xml") == "");
}

TEST(csv_of_plain_values) {
    Store store;
    CHECK(store.snapshot("csv") == "");
    store.put("b", "two words");
    store.put("a", "1");
    store.put("c", "");
    CHECK(store.snapshot("csv") == "a,1\nb,two words\nc,\n");
}

TEST(csv_of_awkward_values) {
    Store store;
    store.put("comma", "x, y");
    store.put("quote", "say \"hi\"");
    store.put("lines", "one\ntwo");
    store.put("only", "\"");
    CHECK(store.snapshot("csv") ==
          "comma,\"x, y\"\n"
          "lines,\"one\ntwo\"\n"
          "only,\"\"\"\"\n"
          "quote,\"say \"\"hi\"\"\"\n");
}

TEST(json_of_awkward_values) {
    Store store;
    store.put("q", "say \"hi\"");
    store.put("s", "back\\slash");
    CHECK(store.snapshot("json") == "{\"q\":\"say \\\"hi\\\"\",\"s\":\"back\\\\slash\"}");
}

TEST_MAIN
