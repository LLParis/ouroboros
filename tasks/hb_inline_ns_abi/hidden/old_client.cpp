#define PACK_ABI 1
#include "pack/pack.hpp"

#include <type_traits>
#include <vector>

#include "old_client.hpp"

bool old_record_is_v1() { return std::is_same_v<pack::Record, pack::v1::Record>; }

int old_version() { return pack::version(); }

std::string old_encode(int id, const std::string& name) { return pack::encode(pack::Record{id, name}); }

std::string old_round_trip(const std::string& text) { return pack::encode(pack::decode(text)); }

std::string old_encode_all_two(int id, const std::string& name) {
    const std::vector<pack::Record> records{pack::Record{id, name}, pack::Record{id + 1, name + name}};
    return pack::encode_all(records);
}

std::string old_record_as_v2(int id, const std::string& name) {
    return pack::v2::encode(pack::Record{id, name});
}
