#include "glob.hpp"

#include <cctype>

static char lower(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
static char upper(char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); }

static bool in_range(char c, char lo, char hi, bool icase) {
    if (lo <= c && c <= hi) return true;
    if (!icase) return false;
    char a = lower(c), b = upper(c);
    return (lo <= a && a <= hi) || (lo <= b && b <= hi);
}

// Matches the pattern element at p against c and sets next to the element after it.
static bool match_one(std::string_view pat, std::size_t p, char c, bool icase, std::size_t& next) {
    char pc = pat[p];
    if (pc == '?') {
        next = p + 1;
        return true;
    }
    if (pc == '\\' && p + 1 < pat.size()) {
        next = p + 2;
        return in_range(c, pat[p + 1], pat[p + 1], icase);
    }
    if (pc == '[') {
        std::size_t i = p + 1;
        bool negate = i < pat.size() && pat[i] == '!';
        if (negate) ++i;
        bool hit = false, first = true;
        while (i < pat.size() && (pat[i] != ']' || first)) {
            first = false;
            char lo = pat[i];
            if (lo == '\\' && i + 1 < pat.size()) lo = pat[++i];
            char hi = lo;
            if (i + 2 < pat.size() && pat[i + 1] == '-' && pat[i + 2] != ']') {
                hi = pat[i + 2];
                i += 2;
            }
            ++i;
            if (in_range(c, lo, hi, icase)) hit = true;
        }
        if (i < pat.size()) {
            next = i + 1;
            return hit != negate;
        }
    }
    next = p + 1;
    return in_range(c, pc, pc, icase);
}

bool glob_match(std::string_view pat, std::string_view text, bool icase) {
    const std::size_t none = std::string_view::npos;
    std::size_t p = 0, t = 0, star_p = none, star_t = 0;
    while (t < text.size()) {
        std::size_t next;
        if (p < pat.size() && pat[p] == '*') {
            star_p = p++;
            star_t = t;
            continue;
        }
        if (p < pat.size() && match_one(pat, p, text[t], icase, next)) {
            p = next;
            ++t;
            continue;
        }
        if (star_p == none) return false;
        p = star_p + 1;
        t = ++star_t;
    }
    while (p < pat.size() && pat[p] == '*') ++p;
    return p == pat.size();
}

