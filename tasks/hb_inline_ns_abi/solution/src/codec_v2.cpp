#include <string>
#include <vector>

#include "pack/pack.hpp"

namespace pack::v2 {

int version() { return 2; }

std::string encode(const Record& record) {
    std::string out = std::to_string(record.id) + ";" + record.name + ";";
    for (std::size_t i = 0; i < record.tags.size(); ++i) {
        if (i > 0) out += ",";
        out += record.tags[i];
    }
    return out;
}

Record decode(const std::string& text) {
    const std::size_t first = text.find(';');
    if (first == std::string::npos) return Record(v1::decode(text));
    const std::size_t second = text.find(';', first + 1);
    Record record(std::stoi(text.substr(0, first)), text.substr(first + 1, second - first - 1));
    const std::string rest = text.substr(second + 1);
    std::size_t start = 0;
    while (start < rest.size()) {
        std::size_t comma = rest.find(',', start);
        if (comma == std::string::npos) comma = rest.size();
        record.tags.push_back(rest.substr(start, comma - start));
        start = comma + 1;
    }
    return record;
}

std::string encode_all(const std::vector<Record>& records) {
    std::string out;
    for (const Record& record : records) out += encode(record) + "\n";
    return out;
}

v1::Record downgrade(const Record& record) { return v1::Record{record.id, record.name}; }

}  // namespace pack::v2
