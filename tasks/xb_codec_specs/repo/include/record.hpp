#pragma once
#include <cstddef>
#include <map>
#include <string>

#include "codec.hpp"

namespace wire {

// Named values kept in their text form. A key is not empty and holds no '=' and no line
// break.
class Record {
public:
    // Stores the form of `value` under `key`, replacing what was there.
    template <class T>
    void set(const std::string& key, const T& value) {
        values_[key] = Codec<T>::encode(value);
    }

    // Reads the value under `key`. Returns false and leaves `out` untouched when there is
    // no such key or its text is not the form of a T.
    template <class T>
    bool get(const std::string& key, T& out) const {
        const auto it = values_.find(key);
        return it != values_.end() && Codec<T>::decode(it->second, out);
    }

    // The same as set<std::string> and set<bool>.
    void set_text(const std::string& key, const std::string& text);
    void set_flag(const std::string& key, bool flag);

    bool has(const std::string& key) const { return values_.count(key) != 0; }
    std::size_t size() const { return values_.size(); }

    // The stored text under `key`, or "" when there is none.
    std::string raw(const std::string& key) const;

    // One line per key in ascending key order: "<key>=<text>" and a '\n'. This relies on
    // the Codec contract that no form contains a line break.
    std::string dump() const;

    // Makes this record what dump() once wrote and returns true. Returns false and leaves
    // the record as it was when a line has no '=' or has nothing before it.
    bool load(const std::string& text);

private:
    std::map<std::string, std::string> values_;
};

inline void Record::set_text(const std::string& key, const std::string& text) {
    values_[key] = Codec<std::string>::encode(text);
}

inline void Record::set_flag(const std::string& key, bool flag) {
    values_[key] = Codec<bool>::encode(flag);
}

}  // namespace wire
