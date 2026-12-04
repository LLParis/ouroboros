#include "query.hpp"

namespace kv {

namespace {

std::string field(const std::string& value) {
    if (value.find_first_of(",\"\n") == std::string::npos) return value;
    std::string out = "\"";
    for (const char c : value) {
        if (c == '"') out += '"';
        out += c;
    }
    out += '"';
    return out;
}

std::string to_csv(const Store& store) {
    std::string out;
    for (const std::string& key : store.keys()) {
        out += key + "," + field(*store.get(key)) + "\n";
    }
    return out;
}

const bool registered = register_exporter("csv", to_csv);

}  // namespace

}  // namespace kv
