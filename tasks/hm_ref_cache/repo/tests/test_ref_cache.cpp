#include <string>
#include <utility>
#include <vector>

#include "asset.hpp"
#include "asset_cache.hpp"
#include "mini_test.hpp"
#include "ref.hpp"

using Names = std::vector<std::string>;

static AssetCache::Loader plain_loader() {
    return [](const std::string& name) { return make_ref<Asset>(name, name.size() * 100); };
}

TEST(handles_count_their_object) {
    CHECK_EQ(Asset::live(), 0);
    Ref<Asset> a = make_ref<Asset>("stone", 10);
    CHECK_EQ(a->use_count(), std::size_t(1));
    {
        Ref<Asset> b = a;
        Ref<Asset> c(std::move(b));
        CHECK_EQ(a->use_count(), std::size_t(2));
        CHECK(!b);
        CHECK(c == a);
    }
    CHECK_EQ(a->use_count(), std::size_t(1));
    a.reset();
    CHECK_EQ(Asset::live(), 0);
}

TEST(dependencies_keep_assets_alive) {
    Ref<Asset> scene = make_ref<Asset>("scene", 1);
    {
        Ref<Asset> mesh = make_ref<Asset>("mesh", 20), skin = make_ref<Asset>("skin", 300), atlas = make_ref<Asset>("atlas", 4000);
        mesh->add_dependency(atlas);
        skin->add_dependency(atlas);
        scene->add_dependency(mesh);
        scene->add_dependency(skin);
    }
    CHECK_EQ(Asset::live(), 4);
    CHECK_EQ(scene->total_bytes(), std::size_t(4321));
    CHECK(scene->depends_on(scene->dependencies()[0]->dependencies()[0].get()));
    scene.reset();
    CHECK_EQ(Asset::live(), 0);
}

TEST(walking_a_chain_with_one_handle) {
    Ref<Asset> cur = make_ref<Asset>("link-0", 1);
    {
        Ref<Asset> tail = cur;
        for (int i = 1; i < 5; ++i) {
            Ref<Asset> next = make_ref<Asset>("link-" + std::to_string(i), 1);
            tail->add_dependency(next);
            tail = next;
        }
    }
    CHECK_EQ(Asset::live(), 5);
    int steps = 0;
    while (!cur->dependencies().empty()) {
        cur = cur->dependencies()[0];
        ++steps;
    }
    CHECK_EQ(steps, 4);
    CHECK_EQ(cur->name(), std::string("link-4"));
    CHECK_EQ(Asset::live(), 1);
}

TEST(the_cache_returns_the_same_object_while_it_is_alive) {
    AssetCache cache(4, plain_loader());
    Ref<Asset> first = cache.load("grass");
    Ref<Asset> second = cache.load("water");
    CHECK(!(first == second));
    CHECK_EQ(first->bytes(), std::size_t(500));
    CHECK_EQ(cache.loads(), std::size_t(2));
    CHECK(cache.alive("grass"));
    CHECK(!cache.alive("lava"));
    CHECK_EQ(cache.tracked(), std::size_t(2));
}

TEST(the_cache_pins_the_most_recent_assets) {
    AssetCache cache(2, plain_loader());
    cache.load("a");
    cache.load("b");
    cache.load("c");
    CHECK(cache.pinned_names() == (Names{"c", "b"}));
    CHECK_EQ(Asset::live(), 2);
    cache.clear();
    CHECK_EQ(Asset::live(), 0);
    CHECK_EQ(cache.tracked(), std::size_t(3));
}

TEST(using_a_pinned_asset_refreshes_its_pin) {
    AssetCache cache(2, plain_loader());
    Ref<Asset> a = cache.load("a");
    cache.load("b");
    CHECK(cache.load("a") == a);
    CHECK_EQ(cache.loads(), std::size_t(2));
    CHECK(cache.pinned_names() == (Names{"a", "b"}));
    cache.load("c");
    CHECK(cache.pinned_names() == (Names{"c", "a"}));
}

TEST(a_weak_handle_expires_with_its_object) {
    Ref<Asset> a = make_ref<Asset>("ghost", 1);
    Weak<Asset> w(a);
    CHECK(!w.expired());
    CHECK(w.lock() == a);
    CHECK_EQ(a->use_count(), std::size_t(1));
    a.reset();
    CHECK(w.expired());
    CHECK(!w.lock());
    CHECK_EQ(Asset::live(), 0);
}

TEST(an_evicted_asset_is_loaded_again) {
    AssetCache cache(1, plain_loader());
    cache.load("a");
    cache.load("b");
    Ref<Asset> again = cache.load("a");
    CHECK_EQ(cache.loads(), std::size_t(3));
    CHECK(!cache.alive("b"));
    CHECK_EQ(cache.alive_count(), std::size_t(1));
    CHECK_EQ(again->name(), std::string("a"));
    CHECK_EQ(again->use_count(), std::size_t(2));
    CHECK_EQ(cache.purge(), std::size_t(1));
    CHECK_EQ(cache.tracked(), std::size_t(1));
}

TEST(an_asset_held_outside_survives_eviction) {
    AssetCache cache(1, plain_loader());
    Ref<Asset> held = cache.load("keep");
    cache.load("other");
    CHECK(cache.pinned_names() == (Names{"other"}));
    CHECK(cache.alive("keep"));
    CHECK(cache.load("keep") == held);
    CHECK_EQ(cache.loads(), std::size_t(2));
}

TEST_MAIN

