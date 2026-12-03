#pragma once
#include <cstddef>
#include <string>
#include <vector>

// Open addressing map from string to int, with linear probing and tombstones.
// The capacity is a power of two and starts at 16.
//
// The table grows only when the live entries need it. A long run of puts and
// erases must not grow it: capacity() never exceeds the larger of 16 and eight
// times the most entries that were ever live at the same time.
class StrMap {
public:
    StrMap();

    // Inserts key, or overwrites its value.
    void put(const std::string& key, int value);

    // On a hit, writes value and returns true.
    bool get(const std::string& key, int& value) const;

    // Returns true if key was present.
    bool erase(const std::string& key);

    std::size_t size() const { return live_; }
    std::size_t capacity() const { return slots_.size(); }

    // Every live key, sorted.
    std::vector<std::string> keys() const;

private:
    enum class State : unsigned char { Empty, Live, Dead };
    struct Slot {
        State state = State::Empty;
        std::string key;
        int value = 0;
    };

    std::size_t locate(const std::string& key) const;
    void rehash(std::size_t capacity);

    std::vector<Slot> slots_;
    std::size_t live_ = 0;
    std::size_t used_ = 0;
};

