#include "query.hpp"

namespace kv {

namespace {

std::string quoted(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    out += '"';
    return out;
}

std::string to_json(const Store& store) {
    std::string out = "{";
    bool first = true;
    for (const std::string& key : store.keys()) {
        if (!first) out += ",";
        first = false;
        out += quoted(key) + ":" + quoted(*store.get(key));
    }
    out += "}";
    return out;
}

const bool registered = register_exporter("json", to_json);

}  // namespace

std::string default_format() { return "json"; }

}  // namespace kv
