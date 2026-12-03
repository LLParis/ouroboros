#include "words.hpp"

Words split_words(const std::string& text) {
    Words out;
    std::size_t start = 0;
    while (start <= text.size()) {
        std::size_t stop = text.find(' ', start);
        if (stop == std::string::npos) stop = text.size();
        if (stop > start) out.push_back(text.substr(start, stop - start));
        start = stop + 1;
    }
    return out;
}

std::string join_words(const Words& words) {
    std::string out;
    for (const std::string& w : words) {
        if (!out.empty()) out += ' ';
        out += w;
    }
    return out;
}

