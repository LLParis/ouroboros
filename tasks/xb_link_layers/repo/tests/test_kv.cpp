#include <cstddef>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "base.hpp"
#include "store.hpp"
#include "query.hpp"

using kv::Store;

TEST(one_limit_for_the_whole_build) {
    CHECK_EQ(kv::kMaxKey, 12);
    CHECK_EQ(kv::built_max_key(), kv::kMaxKey);
    CHECK_EQ(Store::max_key(), kv::kMaxKey);
}

TEST(put_and_get) {
    Store store;
    CHECK(store.put("alpha", "1"));
    CHECK(store.put("beta", "  two  "));
    CHECK(*store.get("alpha") == "1");
    CHECK(*store.get("beta") == "two");
    CHECK(store.get("gamma") == nullptr);
    CHECK_EQ(store.size(), std::size_t(2));
}

TEST(put_refuses_bad_keys) {
    Store store;
    CHECK(!store.put("", "x"));
    CHECK(!store.put("a-key-that-is-far-too-long", "x"));
    CHECK_EQ(store.size(), std::size_t(0));
}

TEST(erase_and_revision) {
    Store store;
    CHECK_EQ(store.revision(), 0L);
    store.put("a", "1");
    store.put("b", "2");
    store.put("a", "3");
    CHECK_EQ(store.revision(), 3L);
    CHECK(store.erase("a"));
    CHECK(!store.erase("a"));
    CHECK_EQ(store.size(), std::size_t(1));
}

TEST(keys_and_prefixes) {
    Store store;
    for (const char* key : {"user.b", "sys.x", "user.a"}) store.put(key, "v");
    CHECK(store.keys() == (std::vector<std::string>{"sys.x", "user.a", "user.b"}));
    CHECK(kv::keys_with_prefix(store, "user.") == (std::vector<std::string>{"user.a", "user.b"}));
    CHECK(kv::keys_with_prefix(store, "none").empty());
    CHECK_EQ(kv::count_value(store, "v"), std::size_t(3));
}

TEST(ranges_of_keys) {
    Store store;
    for (const char* key : {"a", "b", "c", "e"}) store.put(key, "v");
    CHECK(kv::key_range(store, "b", "d") == (std::vector<std::string>{"b", "c"}));
    CHECK(kv::key_range(store, "f", "z").empty());
}

TEST(json_snapshot) {
    Store store;
    CHECK(store.snapshot() == "{}");
    store.put("b", "2");
    store.put("a", "one");
    CHECK(store.snapshot() == "{\"a\":\"one\",\"b\":\"2\"}");
    CHECK(store.snapshot("json") == store.snapshot());
}

TEST(exporters_by_name) {
    CHECK(kv::find_exporter("json") != nullptr);
    CHECK(kv::find_exporter("yaml") == nullptr);
    Store store;
    store.put("k", "v");
    CHECK(store.snapshot("yaml") == "");
    CHECK(kv::find_exporter("json")(store) == "{\"k\":\"v\"}");
}

TEST_MAIN
