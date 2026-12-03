#include <map>

#include "codec.hpp"

static std::map<std::string, CodecFn>& table() {
    static std::map<std::string, CodecFn> codecs;
    return codecs;
}

Registrar::Registrar(const char* name, CodecFn fn) { table()[name] = fn; }

CodecFn find_codec(const std::string& name) {
    auto it = table().find(name);
    return it == table().end() ? nullptr : it->second;
}

std::vector<std::string> codec_names() {
    std::vector<std::string> names;
    for (const auto& entry : table()) names.push_back(entry.first);
    return names;
}

std::string describe_codec(const std::string& name) { return name + CODEC_SEPARATOR + hex_digest(name); }
