#include "list_hook.hpp"

static void take_place(ListHook& self, ListHook& o) noexcept {
    if (!o.prev) return;
    self.prev = o.prev;
    self.next = o.next;
    self.prev->next = &self;
    self.next->prev = &self;
    o.prev = o.next = nullptr;
}

ListHook::~ListHook() { unlink(); }

ListHook::ListHook(const ListHook&) noexcept {}

ListHook& ListHook::operator=(const ListHook&) noexcept { return *this; }

ListHook::ListHook(ListHook&& o) noexcept { take_place(*this, o); }

ListHook& ListHook::operator=(ListHook&& o) noexcept {
    if (this != &o) {
        unlink();
        take_place(*this, o);
    }
    return *this;
}

void ListHook::unlink() noexcept {
    if (!prev) return;
    prev->next = next;
    next->prev = prev;
    prev = next = nullptr;
}

void ListHook::link_before(ListHook& pos) noexcept {
    prev = pos.prev;
    next = &pos;
    pos.prev->next = this;
    pos.prev = this;
}

