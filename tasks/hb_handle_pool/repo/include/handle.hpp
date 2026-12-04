#pragma once
#include <cstdint>
#include <stdexcept>

// ---------------------------------------------------------------------------
// Handles and pools
//
// A Pool<T> stores objects of type T and names each of them with a Handle.
//
//   K1  A handle names one object for as long as that object lives, and
//       names nothing ever after. Once the object has been removed, the
//       handle is dead for good: alive() is false and get() throws
//       StaleHandle, also when its slot has since been given to a new object.
//   K2  The default-constructed Handle is the null handle. It is never alive
//       and no pool ever hands it out.
//   K3  Slots are reused. An insertion takes the slot that was freed most
//       recently, and a pool makes a new slot, with the next slot number,
//       only when it has no free one. So capacity() never exceeds the
//       largest number of objects the pool has held at one time.
//   K4  An object stays where it is: a reference or pointer obtained from
//       get() remains valid until that very object is removed, however many
//       objects are inserted or removed meanwhile.
//   K5  for_each visits the live objects in increasing order of slot number.
//       The function may remove the object it is handed.
//   K6  T does not have to be copyable, movable or default-constructible: a
//       pool constructs its objects in place. A pool can be explicitly
//       instantiated for every such T.
//   K7  Every object is destroyed exactly once: at once when it is removed,
//       and otherwise when the pool is cleared or destroyed.
//   K8  clear() removes every object, so all handles handed out before it
//       are dead for good (K1). The insertions that follow use the slots in
//       increasing order, starting with slot 0.
//   K9  size() is the number of live objects.
// ---------------------------------------------------------------------------

struct Handle {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;
    friend bool operator==(const Handle&, const Handle&) = default;
};

class StaleHandle : public std::runtime_error {
public:
    StaleHandle() : std::runtime_error("the handle names no live object") {}
};
