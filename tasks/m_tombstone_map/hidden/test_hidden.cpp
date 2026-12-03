#include <map>
#include <random>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "strmap.hpp"

TEST(put_after_erased_neighbor_does_not_duplicate) {
    StrMap m;
    m.put("AaAa", 1);
    m.put("AaBB", 2);
    m.put("BBAa", 3);
    CHECK(m.erase("AaAa"));
    m.put("BBAa", 4);
    m.put("AaBB", 5);
    CHECK_EQ(m.size(), std::size_t(2));
    CHECK(m.erase("AaBB"));
    int v = 0;
    CHECK(!m.get("AaBB", v));
    CHECK(m.get("BBAa", v));
    CHECK_EQ(v, 4);
    CHECK_EQ(m.keys().size(), std::size_t(1));
}

TEST(erased_keys_stay_gone_after_growth) {
    StrMap m;
    for (int i = 0; i < 10; ++i) m.put("k" + std::to_string(i), i);
    for (int i = 0; i < 10; i += 2) m.erase("k" + std::to_string(i));
    for (int i = 100; i < 400; ++i) m.put("k" + std::to_string(i), i);
    CHECK_EQ(m.size(), std::size_t(305));
    int v = 0;
    for (int i = 0; i < 10; i += 2) CHECK(!m.get("k" + std::to_string(i), v));
    CHECK_EQ(m.keys().size(), std::size_t(305));
}

TEST(reinserted_key_keeps_its_latest_value_after_growth) {
    StrMap m;
    m.put("Aa", 1);
    m.put("BB", 2);
    m.erase("Aa");
    m.erase("BB");
    m.put("BB", 3);
    m.put("Aa", 4);
    for (int i = 100; i < 400; ++i) m.put("k" + std::to_string(i), i);
    int v = 0;
    CHECK(m.get("Aa", v));
    CHECK_EQ(v, 4);
    CHECK(m.get("BB", v));
    CHECK_EQ(v, 3);
}

TEST(churn_does_not_grow_the_table) {
    StrMap m;
    for (int i = 0; i < 40000; ++i) {
        m.put("k" + std::to_string(i % 9000), i);
        if (i >= 3) m.erase("k" + std::to_string((i - 3) % 9000));
        CHECK(m.capacity() <= 32);
    }
    CHECK_EQ(m.size(), std::size_t(3));
    StrMap big;
    for (int i = 0; i < 1000; ++i) big.put("k" + std::to_string(i), i);
    for (int i = 0; i < 20000; ++i) {
        big.erase("k" + std::to_string(i % 1000));
        big.put("k" + std::to_string(i % 1000), i);
    }
    CHECK(big.capacity() <= 8000);
}

TEST(any_key_bytes_are_fine) {
    StrMap m;
    std::string high(40, static_cast<char>(0xE9));
    std::string nul("a\0b", 3), nul2("a\0c", 3);
    m.put(high, 1);
    m.put(nul, 2);
    m.put(nul2, 3);
    m.put("", 4);
    int v = 0;
    CHECK(m.get(high, v));
    CHECK_EQ(v, 1);
    CHECK(m.get(nul, v));
    CHECK_EQ(v, 2);
    CHECK(m.get("", v));
    CHECK_EQ(v, 4);
}

TEST(matches_std_map_under_random_load) {
    for (unsigned seed : {1u, 2u, 3u, 4u}) {
        std::mt19937 gen(seed);
        StrMap m;
        std::map<std::string, int> model;
        std::vector<std::string> pool = {"AaAa", "AaBB", "BBAa", "BBBB", "", "AaAaAa", "AaAaBB", "BBBBBB"};
        for (int i = 0; i < 60 + int(seed) * 80; ++i) pool.push_back("key-number-" + std::to_string(i));
        for (int step = 0; step < 20000; ++step) {
            const std::string& key = pool[gen() % pool.size()];
            unsigned op = gen() % (seed % 2 ? 3 : 4);
            int v = -1;
            if (op == 0) {
                m.put(key, step);
                model[key] = step;
            } else if (op == 1) {
                bool hit = m.get(key, v);
                auto it = model.find(key);
                CHECK_EQ(hit, it != model.end());
                if (hit) CHECK_EQ(v, it->second);
            } else {
                CHECK_EQ(m.erase(key), model.erase(key) == 1);
            }
            CHECK_EQ(m.size(), model.size());
        }
        std::vector<std::string> keys;
        for (auto& kv : model) keys.push_back(kv.first);
        CHECK(m.keys() == keys);
    }
}

TEST_MAIN
