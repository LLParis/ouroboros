#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Names one element of a SlotMap. A default-constructed handle names nothing.
struct Handle {
    std::uint32_t index = 0;
    std::uint32_t generation = 0;
    friend bool operator==(const Handle&, const Handle&) = default;
};

// A table of strings addressed by handles that are cheap to check.
//
// Every slot carries a generation number. A handle is valid from the insert
// that returned it until that element is erased or the map is cleared, and
// never again after that: when a slot is reused, the new handle differs from
// every handle handed out before. Any other handle is simply not valid,
// whether it is stale, was never issued, has an index beyond the slots that
// exist, or is default-constructed. For a handle that is not valid, get
// returns nullptr, alive returns false and erase returns false, and nothing
// is read or written out of bounds. All of this holds for an empty map too.
//
// Slots are reused before new ones are made: slot_count() grows only when an
// insert finds no erased slot, and of the erased slots the one erased most
// recently is reused first.
class SlotMap {
public:
    SlotMap() = default;
    ~SlotMap();
    SlotMap(const SlotMap&) = delete;
    SlotMap& operator=(const SlotMap&) = delete;

    Handle insert(std::string value);
    // Removes the element. Returns false and changes nothing when h is not valid.
    bool erase(Handle h);
    // The element, or nullptr when h is not valid. The pointer is good until
    // the next insert, erase or clear.
    std::string* get(Handle h);
    const std::string* get(Handle h) const;
    bool alive(Handle h) const { return get(h) != nullptr; }

    // Number of live elements.
    std::size_t size() const { return size_; }
    // Number of slots made so far, live or erased.
    std::size_t slot_count() const { return count_; }

    // The handles of all live elements, in ascending index order.
    std::vector<Handle> handles() const;

    // Erases every element. Every handle issued so far stops being valid for
    // good. The slots are kept for reuse, so slot_count() does not change.
    void clear();

private:
    static constexpr std::uint32_t kNone = 0xFFFFFFFFu;

    struct Slot {
        std::string value;
        std::uint32_t generation = 1;
        std::uint32_t next_free = kNone;  // next slot on the free list
        bool live = false;
    };

    Slot* find(Handle h) const;
    void grow();

    Slot* slots_ = nullptr;
    std::uint32_t cap_ = 0;            // allocated slots
    std::uint32_t count_ = 0;          // slots made so far
    std::uint32_t free_head_ = kNone;  // most recently erased slot
    std::size_t size_ = 0;
};

