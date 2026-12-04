#pragma once
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "codec.hpp"

// The Codecs of bool, std::string and std::vector. They meet the contract in codec.hpp.
//
//   bool         kind "bool". "true" or "false", and decode accepts nothing else.
//
//   std::string  kind "text". The characters between two double quotes, where a double
//                quote is written \" , a backslash \\ and a line break \n . Every other
//                character stands for itself. decode accepts exactly the texts that
//                encode can produce.
//
//   std::vector  kind "list". '[', the forms of the elements separated by ',' and ']'.
//                The empty vector is "[]". Any element type with a Codec will do, also
//                std::string, another vector or a type of the application, and the
//                contract holds whatever characters the forms of the elements contain.

namespace wire {

template <>
struct Codec<bool> {
    static constexpr const char* kind = "bool";
    static std::string encode(const bool& value);
    static bool decode(const std::string& text, bool& out);
};

template <>
struct Codec<std::string> {
    static constexpr const char* kind = "text";
    static std::string encode(const std::string& value);
    static bool decode(const std::string& text, std::string& out);
};

inline std::string Codec<bool>::encode(const bool& value) { return value ? "true" : "false"; }

inline bool Codec<bool>::decode(const std::string& text, bool& out) {
    if (text != "true" && text != "false") return false;
    out = text == "true";
    return true;
}

inline std::string Codec<std::string>::encode(const std::string& value) {
    std::string out = "\"";
    for (const char c : value) {
        if (c == '\n') {
            out += "\\n";
            continue;
        }
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    out += '"';
    return out;
}

inline bool Codec<std::string>::decode(const std::string& text, std::string& out) {
    if (text.size() < 2 || text.front() != '"' || text.back() != '"') return false;
    std::string value;
    for (std::size_t i = 1; i + 1 < text.size(); ++i) {
        const char c = text[i];
        if (c == '"' || c == '\n') return false;
        if (c != '\\') {
            value += c;
            continue;
        }
        if (++i + 1 >= text.size()) return false;
        const char escaped = text[i];
        if (escaped == 'n') {
            value += '\n';
        } else if (escaped == '"' || escaped == '\\') {
            value += escaped;
        } else {
            return false;
        }
    }
    out = value;
    return true;
}

namespace detail {

// The pieces of the inside of a list form, one per element.
inline std::vector<std::string> split_items(const std::string& body) {
    std::vector<std::string> items;
    std::string current;
    int depth = 0;
    bool quoted = false;
    for (std::size_t i = 0; i < body.size(); ++i) {
        const char c = body[i];
        if (quoted) {
            current += c;
            if (c == '\\' && i + 1 < body.size()) {
                current += body[++i];
            } else if (c == '"') {
                quoted = false;
            }
            continue;
        }
        if (c == '"') quoted = true;
        if (c == '[' || c == '(') ++depth;
        if (c == ']' || c == ')') --depth;
        if (c == ',' && depth == 0) {
            items.push_back(current);
            current.clear();
            continue;
        }
        current += c;
    }
    items.push_back(current);
    return items;
}

}  // namespace detail

template <class T>
struct Codec<std::vector<T>> {
    static constexpr const char* kind = "list";

    static std::string encode(const std::vector<T>& value) {
        std::string out = "[";
        for (std::size_t i = 0; i < value.size(); ++i) {
            if (i > 0) out += ",";
            out += Codec<T>::encode(value[i]);
        }
        out += "]";
        return out;
    }

    static bool decode(const std::string& text, std::vector<T>& out) {
        if (text.size() < 2 || text.front() != '[' || text.back() != ']') return false;
        const std::string body = text.substr(1, text.size() - 2);
        std::vector<T> value;
        if (!body.empty()) {
            for (const std::string& item : detail::split_items(body)) {
                T element{};
                if (!Codec<T>::decode(item, element)) return false;
                value.push_back(std::move(element));
            }
        }
        out = std::move(value);
        return true;
    }
};

}  // namespace wire
