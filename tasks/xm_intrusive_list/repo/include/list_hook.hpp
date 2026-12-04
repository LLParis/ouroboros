#pragma once

// The link an object carries so that an intrusive list can chain it.
//
// A hook is either unlinked (prev == next == nullptr) or sits in exactly one
// ring of hooks, where a->next == b exactly when b->prev == a. A list's own
// sentinel hook is part of its ring; a ring made of a sentinel alone is an
// empty list.
//
// - A new hook is unlinked.
// - Destroying a linked hook takes it out of its ring first; its two
//   neighbours become neighbours of each other.
// - Copying never copies membership: a copy-constructed hook is unlinked, and
//   copy assignment changes the links of neither hook.
// - Moving transfers membership. A move-constructed hook stands exactly where
//   the source stood (same neighbours, same position) and the source is
//   unlinked; if the source was unlinked, so is the new hook. Move assignment
//   first takes the target out of whatever ring it is in, then does the same.
//   Move-assigning a hook to itself changes nothing.
// - unlink() on an unlinked hook does nothing.
//
// The fields are public for the containers that use hooks; nothing else
// should write them.
struct ListHook {
    ListHook* prev = nullptr;
    ListHook* next = nullptr;

    ListHook() noexcept = default;
    ~ListHook();
    ListHook(const ListHook& o) noexcept;
    ListHook& operator=(const ListHook& o) noexcept;
    ListHook(ListHook&& o) noexcept;
    ListHook& operator=(ListHook&& o) noexcept;

    bool is_linked() const noexcept { return prev != nullptr; }
    void unlink() noexcept;
    // Puts this hook, which must be unlinked, directly before pos, which must
    // be linked.
    void link_before(ListHook& pos) noexcept;
};

