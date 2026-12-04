#include <string>
#include <vector>

#include "pack/pack.hpp"

namespace pack::v1 {

int version() { return 1; }

std::string encode(const Record& record) { return std::to_string(record.id) + ":" + record.name; }

Record decode(const std::string& text) {
    const std::size_t colon = text.find(':');
    return Record{std::stoi(text.substr(0, colon)), text.substr(colon + 1)};
}

std::string encode_all(const std::vector<Record>& records) {
    std::string out;
    for (const Record& record : records) out += v1::encode(record) + "\n";
    return out;
}

}  // namespace pack::v1
