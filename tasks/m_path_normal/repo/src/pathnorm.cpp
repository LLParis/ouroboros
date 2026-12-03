#include "pathnorm.hpp"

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
            if (!kept.empty()) kept.pop_back();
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
    if (absolute && out.empty()) out = "/";
    return out;
}

std::vector<std::string_view> path_components(std::string_view path) {
    std::string clean = normalize_path(path);
    std::vector<std::string_view> parts;
    std::size_t i = 0;
    while (i < clean.size()) {
        std::size_t j = clean.find('/', i);
        if (j == std::string::npos) j = clean.size();
        if (j > i) parts.push_back(std::string_view(clean).substr(i, j - i));
        i = j + 1;
    }
    return parts;
}

std::string join_paths(std::string_view base, std::string_view rel) {
    if (is_absolute(rel)) return normalize_path(rel);
    std::string whole(base);
    whole += '/';
    whole += rel;
    return normalize_path(whole);
}

bool is_inside(std::string_view dir, std::string_view path) {
    std::string d = normalize_path(dir), p = normalize_path(path);
    return p.size() >= d.size() && p.compare(0, d.size(), d) == 0;
}

