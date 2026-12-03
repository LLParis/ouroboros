#include "pathnorm.hpp"

#include <algorithm>

static bool is_absolute(std::string_view path) { return !path.empty() && path.front() == '/'; }

// The components that survive normalization, as views into path.
static std::vector<std::string_view> reduce(std::string_view path) {
    const bool absolute = is_absolute(path);
    std::vector<std::string_view> kept;
    std::size_t i = 0;
    while (i < path.size()) {
        std::size_t j = path.find('/', i);
        if (j == std::string_view::npos) j = path.size();
        std::string_view name = path.substr(i, j - i);
        i = j + 1;
        if (name.empty() || name == ".") continue;
        if (name == "..") {
            if (!kept.empty() && kept.back() != "..") kept.pop_back();
            else if (!absolute) kept.push_back(name);
            continue;
        }
        kept.push_back(name);
    }
    return kept;
}

std::string normalize_path(std::string_view path) {
    const bool absolute = is_absolute(path);
    std::string out;
    for (std::string_view name : reduce(path)) {
        if (absolute || !out.empty()) out += '/';
        out += name;
    }
    if (out.empty()) return absolute ? "/" : ".";
    return out;
}

std::vector<std::string_view> path_components(std::string_view path) { return reduce(path); }

std::string join_paths(std::string_view base, std::string_view rel) {
    if (is_absolute(rel) || base.empty()) return normalize_path(rel);
    std::string whole(base);
    whole += '/';
    whole += rel;
    return normalize_path(whole);
}

bool is_inside(std::string_view dir, std::string_view path) {
    if (is_absolute(dir) != is_absolute(path)) return false;
    std::vector<std::string_view> d = reduce(dir), p = reduce(path);
    if (d.size() > p.size()) return false;
    if (!std::equal(d.begin(), d.end(), p.begin())) return false;
    return d.size() == p.size() || p[d.size()] != "..";
}

