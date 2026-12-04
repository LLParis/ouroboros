#pragma once
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// One JSON value. Only the fields that belong to `kind` are meaningful.
struct Value {
    enum class Kind { Null, Bool, Number, String, Array, Object };

    Kind kind = Kind::Null;
    bool boolean = false;
    double number = 0.0;
    std::string string;                                   // UTF-8 bytes; may contain '\0'
    std::vector<Value> items;                             // Array elements, in order
    std::vector<std::pair<std::string, Value>> members;   // Object members, in order

    // The value of member `key`, or nullptr when this is not an object or has
    // no such member.
    const Value* find(std::string_view key) const {
        for (const auto& m : members) {
            if (m.first == key) return &m.second;
        }
        return nullptr;
    }
};

// Thrown for every text that is not valid JSON under the rules in
// json_lexer.hpp and json_parser.hpp. `offset` is a byte offset into the
// input; each rule says which one.
struct ParseError : std::runtime_error {
    std::size_t offset;
    ParseError(std::size_t off, const std::string& what) : std::runtime_error(what), offset(off) {}
};

