#include <string>
#include <string_view>
#include <vector>

#include "mini_test.hpp"
#include "pathnorm.hpp"

using Views = std::vector<std::string_view>;

TEST(collapses_slashes_and_single_dots) {
    CHECK_EQ(normalize_path("/usr//lib/./x"), std::string("/usr/lib/x"));
    CHECK_EQ(normalize_path("a/./b//c"), std::string("a/b/c"));
    CHECK_EQ(normalize_path("/a/b/"), std::string("/a/b"));
    CHECK_EQ(normalize_path("a/"), std::string("a"));
}

TEST(dot_dot_removes_the_name_before_it) {
    CHECK_EQ(normalize_path("/a/b/../c"), std::string("/a/c"));
    CHECK_EQ(normalize_path("a/b/c/../../d"), std::string("a/d"));
    CHECK_EQ(normalize_path("/a/.."), std::string("/"));
}

TEST(dot_dot_at_the_root_and_at_the_front) {
    CHECK_EQ(normalize_path("/../a"), std::string("/a"));
    CHECK_EQ(normalize_path("/.."), std::string("/"));
    CHECK_EQ(normalize_path("../a"), std::string("../a"));
    CHECK_EQ(normalize_path("a/../../b"), std::string("../b"));
}

TEST(root_and_plain_names) {
    CHECK_EQ(normalize_path("/"), std::string("/"));
    CHECK_EQ(normalize_path("///"), std::string("/"));
    CHECK_EQ(normalize_path("file"), std::string("file"));
    CHECK_EQ(normalize_path(".git/config"), std::string(".git/config"));
    CHECK_EQ(normalize_path(".../x"), std::string(".../x"));
}

TEST(join_resolves_against_the_base) {
    CHECK_EQ(join_paths("/srv/www", "img/logo.png"), std::string("/srv/www/img/logo.png"));
    CHECK_EQ(join_paths("/srv/www", "/etc/hosts"), std::string("/etc/hosts"));
    CHECK_EQ(join_paths("a/b", "../c"), std::string("a/c"));
    CHECK_EQ(join_paths("/a", ""), std::string("/a"));
}

TEST(inside_a_directory) {
    CHECK(is_inside("/srv/www", "/srv/www/img/x.png"));
    CHECK(is_inside("/srv/www", "/srv/www"));
    CHECK(is_inside("/srv/www/", "/srv/./www/a/.."));
    CHECK(!is_inside("/srv/www", "/srv/other"));
    CHECK(!is_inside("/srv/www/img", "/srv/www"));
}

TEST(paths_with_nothing_left) {
    CHECK_EQ(normalize_path(""), std::string("."));
    CHECK_EQ(normalize_path("."), std::string("."));
    CHECK_EQ(normalize_path("./"), std::string("."));
    CHECK_EQ(normalize_path("a/.."), std::string("."));
}

TEST(components_of_a_long_path) {
    const std::string path = "/var/lib/application-data/./cache//thumbnails/../index.db";
    Views parts = path_components(path);
    CHECK(parts == (Views{"var", "lib", "application-data", "cache", "index.db"}));
}

TEST_MAIN

