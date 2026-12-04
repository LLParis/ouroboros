#include <string>
#include <vector>

#include "pack/pack.hpp"

namespace pack {

int version() { return 1; }

std::string encode(const Record& record) { return std::to_string(record.id) + ":" + record.name; }

Record decode(const std::string& text) {
    const std::size_t colon = text.rfind(':');
    return Record{std::stoi(text.substr(0, colon)), text.substr(colon + 1)};
}

std::string encode_all(const std::vector<Record>& records) {
    std::string out;
    for (const Record& record : records) out += pack::encode(record) + "\n";
    return out;
}

}  // namespace pack
