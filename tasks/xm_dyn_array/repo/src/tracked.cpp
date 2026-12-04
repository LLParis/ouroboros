#include "tracked.hpp"

#include <stdexcept>
#include <utility>

int Tracked::live = 0;
int Tracked::copies = 0;
int Tracked::moves = 0;
int Tracked::fuse = 0;

static void burn() {
    if (Tracked::fuse > 0 && --Tracked::fuse == 0) throw std::runtime_error("Tracked: fuse burned");
}

static std::string note_for(int v) { return "tracked value " + std::to_string(v) + " with a note long enough to live on the heap"; }

Tracked::Tracked(int v) : value(v), note(note_for(v)) { ++live; }

Tracked::Tracked(const Tracked& o) : value(o.value), note((burn(), o.note)) {
    ++live;
    ++copies;
}

Tracked::Tracked(Tracked&& o) : value(o.value), note((burn(), std::move(o.note))) {
    o.value = -1;
    o.note.clear();
    ++live;
    ++moves;
}

Tracked& Tracked::operator=(const Tracked& o) {
    value = o.value;
    note = o.note;
    return *this;
}

Tracked& Tracked::operator=(Tracked&& o) noexcept {
    if (this != &o) {
        value = o.value;
        note = std::move(o.note);
        o.value = -1;
        o.note.clear();
    }
    return *this;
}

Tracked::~Tracked() { --live; }

void Tracked::reset_counters() { copies = moves = fuse = 0; }

