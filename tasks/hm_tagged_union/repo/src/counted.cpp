#include "counted.hpp"

#include <stdexcept>
#include <utility>

int Counted::live = 0;
int Counted::fuse = 0;

static std::string note_for(int v) { return "counted value " + std::to_string(v) + " with a note long enough for the heap"; }

Counted::Counted(int v) : value(v), note(note_for(v)) { ++live; }

Counted::Counted(const Counted& o) : value(o.value) {
    if (fuse > 0 && --fuse == 0) throw std::runtime_error("Counted: copy refused");
    note = o.note;
    ++live;
}

Counted::Counted(Counted&& o) noexcept : value(o.value), note(std::move(o.note)) {
    o.value = -1;
    ++live;
}

Counted& Counted::operator=(const Counted& o) {
    value = o.value;
    note = o.note;
    return *this;
}

Counted& Counted::operator=(Counted&& o) noexcept {
    if (this != &o) {
        value = o.value;
        note = std::move(o.note);
        o.value = -1;
    }
    return *this;
}

Counted::~Counted() { --live; }

