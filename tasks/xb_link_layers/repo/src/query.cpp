#include "query.hpp"

#include <map>

namespace kv {

namespace {

std::map<std::string, Exporter>& exporters() {
    static std::map<std::string, Exporter> table;
    return table;
}

}  // namespace

std::vector<std::string> keys_with_prefix(const Store& store, const std::string& prefix) {
    std::vector<std::string> out;
    for (const std::string& key : store.keys()) {
        if (starts_with(key, prefix)) out.push_back(key);
    }
    return out;
}

std::vector<std::string> key_range(const Store& store, const std::string& first, const std::string& last) {
    std::vector<std::string> out;
    for (const std::string& key : store.keys()) {
        if (key >= first && key <= last) out.push_back(key);
    }
    return out;
}

std::size_t count_value(const Store& store, const std::string& value) {
    std::size_t count = 0;
    for (const std::string& key : store.keys()) {
        if (*store.get(key) == value) ++count;
    }
    return count;
}

bool register_exporter(const std::string& name, Exporter exporter) {
    return exporters().emplace(name, exporter).second;
}

Exporter find_exporter(const std::string& name) {
    const auto it = exporters().find(name);
    return it == exporters().end() ? nullptr : it->second;
}

std::vector<std::string> exporter_names() {
    std::vector<std::string> out;
    for (const auto& item : exporters()) out.push_back(item.first);
    return out;
}

}  // namespace kv
