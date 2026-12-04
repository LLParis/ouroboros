#pragma once
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "base.hpp"

namespace kv {

// Text values by key (libstore.a).
class Store {
public:
    // Stores trim(value) under `key`, replacing what was there. Refuses exactly the keys
    // for which key_ok(key) is false: it then returns false and nothing changes.
    bool put(const std::string& key, const std::string& value);

    // The value under `key`, or nullptr.
    const std::string* get(const std::string& key) const;

    // Removes `key`. Returns whether it was there.
    bool erase(const std::string& key);

    std::size_t size() const { return items_.size(); }

    // All keys in ascending order.
    std::vector<std::string> keys() const;

    // How often the content has changed since the store was made. It starts at 0 and
    // goes up by one for every call after which the store holds something different from
    // what it held before the call: a put that added a key or replaced a value by a
    // different one, an erase that removed a key. A call that leaves the content exactly
    // as it was does not count.
    long revision() const { return revision_; }

    // The content in the form of the named exporter (see query.hpp). "" names the
    // default format. A name no exporter has gives "".
    std::string snapshot(const std::string& format = "") const;

    // KV_MAX_KEY as libstore.a was compiled with it.
    static int max_key();

private:
    std::map<std::string, std::string> items_;
    long revision_ = 0;
};

}  // namespace kv
