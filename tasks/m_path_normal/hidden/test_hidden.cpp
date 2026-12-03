#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "mini_test.hpp"
#include "pathnorm.hpp"

using Views = std::vector<std::string_view>;

TEST(parent_steps_in_a_row_are_kept) {
    CHECK_EQ(normalize_path("../.."), std::string("../.."));
    CHECK_EQ(normalize_path("../../a"), std::string("../../a"));
    CHECK_EQ(normalize_path("a/../.."), std::string(".."));
    CHECK_EQ(normalize_path("a/../../.."), std::string("../.."));
    CHECK_EQ(normalize_path("../a/../.."), std::string("../.."));
    CHECK_EQ(normalize_path("../../a/b/../../.."), std::string("../../.."));
}

TEST(the_root_swallows_every_parent_step) {
    CHECK_EQ(normalize_path("/../../.."), std::string("/"));
    CHECK_EQ(normalize_path("/a/../../b/.."), std::string("/"));
    CHECK_EQ(normalize_path("//a//.."), std::string("/"));
    CHECK_EQ(normalize_path("/../../x/./y/"), std::string("/x/y"));
}

TEST(dotted_names_are_ordinary) {
    CHECK_EQ(normalize_path("..."), std::string("..."));
    CHECK_EQ(normalize_path("a/.../b"), std::string("a/.../b"));
    CHECK_EQ(normalize_path("..a/.b/c.."), std::string("..a/.b/c.."));
    CHECK_EQ(normalize_path("a/..b/.."), std::string("a"));
    CHECK_EQ(normalize_path("/.hidden/"), std::string("/.hidden"));
}

TEST(a_trailing_slash_never_survives) {
    CHECK_EQ(normalize_path("a/b///"), std::string("a/b"));
    CHECK_EQ(normalize_path("../"), std::string(".."));
    CHECK_EQ(normalize_path("/a/./"), std::string("/a"));
    CHECK_EQ(normalize_path("./././"), std::string("."));
    CHECK_EQ(normalize_path("a/b/../../"), std::string("."));
}

TEST(join_with_empty_and_relative_bases) {
    CHECK_EQ(join_paths("", "a/b"), std::string("a/b"));
    CHECK_EQ(join_paths("", ""), std::string("."));
    CHECK_EQ(join_paths("", "../x"), std::string("../x"));
    CHECK_EQ(join_paths(".", "a"), std::string("a"));
    CHECK_EQ(join_paths("a", ".."), std::string("."));
    CHECK_EQ(join_paths("a", "../../b"), std::string("../b"));
    CHECK_EQ(join_paths("/", ".."), std::string("/"));
    CHECK_EQ(join_paths("x", "/"), std::string("/"));
    CHECK_EQ(join_paths("/a/b/", "./c/"), std::string("/a/b/c"));
}

TEST(inside_needs_whole_components) {
    CHECK(!is_inside("/a", "/ab"));
    CHECK(!is_inside("/srv/www", "/srv/www-old/x"));
    CHECK(is_inside("/", "/a"));
    CHECK(is_inside("/", "/"));
    CHECK(is_inside("/", "/../x"));
    CHECK(!is_inside("/a/b", "/a"));
    CHECK(!is_inside("/a", "a"));
    CHECK(!is_inside("a", "/a"));
    CHECK(!is_inside("/", "a"));
}

TEST(inside_for_relative_paths) {
    CHECK(is_inside(".", "a/b"));
    CHECK(is_inside("", "."));
    CHECK(is_inside("a", "a/b/../c"));
    CHECK(is_inside("a/b/..", "a"));
    CHECK(!is_inside("a", "ab"));
    CHECK(!is_inside("a", "."));
    CHECK(!is_inside(".", "../a"));
    CHECK(!is_inside(".", ".."));
    CHECK(!is_inside("..", "../.."));
    CHECK(is_inside("..", "../a"));
    CHECK(is_inside("..", ".."));
    CHECK(is_inside("../x", "../x/y"));
    CHECK(!is_inside("../x", "../y"));
}

static bool within(std::string_view part, const std::string& buffer) {
    return part.data() >= buffer.data() && part.data() + part.size() <= buffer.data() + buffer.size();
}

TEST(components_are_views_into_the_argument) {
    const std::string path = "/opt/toolchains/./gcc-13.2.0//bin/../lib64/libstdc++.so.6";
    Views parts = path_components(path);
    CHECK_EQ(parts.size(), std::size_t(5));
    for (std::string_view part : parts) CHECK(within(part, path));
    CHECK(parts == (Views{"opt", "toolchains", "gcc-13.2.0", "lib64", "libstdc++.so.6"}));
    const std::string small = "x/../y/z";
    Views few = path_components(small);
    CHECK_EQ(few.size(), std::size_t(2));
    for (std::string_view part : few) CHECK(within(part, small));
    CHECK(few == (Views{"y", "z"}));
    CHECK(path_components("/").empty());
    CHECK(path_components("").empty());
    CHECK(path_components("./.").empty());
    CHECK(path_components("b/..").empty());
    CHECK(path_components("../a") == (Views{"..", "a"}));
}

struct Plain {
    bool absolute = false;
    std::vector<std::string> parts;
    std::string text;
};

static Plain plain_normal(const std::string& path) {
    Plain out;
    out.absolute = !path.empty() && path[0] == '/';
    std::string cur;
    auto flush = [&] {
        if (cur == "..") {
            if (!out.parts.empty() && out.parts.back() != "..") out.parts.pop_back();
            else if (!out.absolute) out.parts.push_back(cur);
        } else if (!cur.empty() && cur != ".") {
            out.parts.push_back(cur);
        }
        cur.clear();
    };
    for (char c : path) {
        if (c == '/') flush();
        else cur += c;
    }
    flush();
    out.text = out.absolute ? "/" : "";
    for (std::size_t i = 0; i < out.parts.size(); ++i) {
        if (i > 0) out.text += '/';
        out.text += out.parts[i];
    }
    if (out.text.empty()) out.text = ".";
    return out;
}

TEST(random_paths_match_a_reference) {
    const char* pieces[] = {"a", "bb", ".", "..", "", "...", ".x", "..", "c"};
    std::mt19937 gen(404);
    auto make = [&] {
        std::string path = gen() % 3 == 0 ? "/" : "";
        for (unsigned n = gen() % 7; n > 0; --n) {
            path += pieces[gen() % 9];
            if (gen() % 5 != 0) path += '/';
        }
        return path;
    };
    for (int i = 0; i < 20000; ++i) {
        const std::string path = make(), other = make();
        Plain want = plain_normal(path), second = plain_normal(other);
        CHECK_EQ(normalize_path(path), want.text);
        CHECK_EQ(normalize_path(want.text), want.text);
        Views got = path_components(path);
        CHECK_EQ(got.size(), want.parts.size());
        for (std::size_t k = 0; k < got.size(); ++k) {
            CHECK(within(got[k], path));
            CHECK(got[k] == want.parts[k]);
        }
        std::string joined = second.absolute || path.empty() ? second.text : plain_normal(path + "/" + other).text;
        CHECK_EQ(join_paths(path, other), joined);
        bool inside = want.absolute == second.absolute && want.parts.size() <= second.parts.size();
        for (std::size_t k = 0; inside && k < want.parts.size(); ++k) inside = want.parts[k] == second.parts[k];
        if (inside && second.parts.size() > want.parts.size()) inside = second.parts[want.parts.size()] != "..";
        CHECK_EQ(is_inside(path, other), inside);
    }
}

TEST_MAIN
