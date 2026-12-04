#include "ini.hpp"

#include <sstream>

namespace {

std::string trimmed(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    const std::size_t last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

bool starts_comment(const std::string& text) { return text.empty() || text[0] == ';' || text[0] == '#'; }

std::string value_of(const std::string& written, int line) {
    const std::string text = trimmed(written);
    if (!text.empty() && text[0] == '"') {
        const std::size_t close = text.find('"', 1);
        if (close == std::string::npos) throw ParseError(line, "the quote is not closed");
        if (!starts_comment(trimmed(text.substr(close + 1)))) throw ParseError(line, "text after the closing quote");
        return text.substr(1, close - 1);
    }
    std::size_t cut = std::string::npos;
    for (std::size_t i = 0; i < text.size() && cut == std::string::npos; ++i) {
        if (text[i] != ';' && text[i] != '#') continue;
        if (i == 0 || text[i - 1] == ' ' || text[i - 1] == '\t') cut = i;
    }
    return trimmed(text.substr(0, cut));
}

}  // namespace

Document parse_ini(const std::string& text) {
    Document document;
    document.sections.push_back(Section{"", {}});
    std::size_t current = 0;
    std::istringstream lines(text);
    std::string raw;
    int number = 0;
    while (std::getline(lines, raw)) {
        ++number;
        const std::string line = trimmed(raw);
        if (starts_comment(line)) continue;
        if (line[0] == '[') {
            const std::size_t close = line.find(']');
            if (close == std::string::npos) throw ParseError(number, "the section header is not closed");
            if (!starts_comment(trimmed(line.substr(close + 1)))) throw ParseError(number, "text after the header");
            const std::string name = trimmed(line.substr(1, close - 1));
            if (name.empty()) throw ParseError(number, "the section has no name");
            current = document.sections.size();
            for (std::size_t i = 0; i < document.sections.size(); ++i) {
                if (document.sections[i].name == name) current = i;
            }
            if (current == document.sections.size()) document.sections.push_back(Section{name, {}});
            continue;
        }
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) throw ParseError(number, "neither a header nor an entry");
        const std::string key = trimmed(line.substr(0, equals));
        if (key.empty()) throw ParseError(number, "the entry has no key");
        const std::string value = value_of(line.substr(equals + 1), number);
        Section& section = document.sections[current];
        for (const Entry& entry : section.entries) {
            if (entry.key == key) throw ParseError(number, "key '" + key + "' occurs twice in its section");
        }
        section.entries.push_back(Entry{key, value, number});
    }
    return document;
}
