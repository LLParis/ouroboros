#include "strmap.hpp"

#include <algorithm>
#include <utility>

static std::size_t hash_of(const std::string& key) {
    std::size_t h = 7;
    for (char c : key) h = h * 31 + static_cast<unsigned char>(c);
    return h;
}

StrMap::StrMap() : slots_(16) {}

std::size_t StrMap::locate(const std::string& key) const {
    std::size_t mask = slots_.size() - 1;
    std::size_t i = hash_of(key) & mask;
    std::size_t reuse = slots_.size();
    while (true) {
        const Slot& s = slots_[i];
        if (s.state == State::Empty) return reuse != slots_.size() ? reuse : i;
        if (s.state == State::Dead) {
            if (reuse == slots_.size()) reuse = i;
        } else if (s.key == key) {
            return i;
        }
        i = (i + 1) & mask;
    }
}

void StrMap::rehash(std::size_t capacity) {
    std::vector<Slot> old = std::move(slots_);
    slots_.assign(capacity, Slot{});
    live_ = used_ = 0;
    for (Slot& s : old) {
        if (s.state == State::Live) {
            std::size_t at = locate(s.key);
            slots_[at] = Slot{State::Live, std::move(s.key), s.value};
            ++live_;
            ++used_;
        }
    }
}

void StrMap::put(const std::string& key, int value) {
    std::size_t at = locate(key);
    if (slots_[at].state == State::Live) {
        slots_[at].value = value;
        return;
    }
    if (slots_[at].state == State::Empty) {
        if ((used_ + 1) * 4 > slots_.size() * 3) {
            rehash(live_ * 2 >= slots_.size() ? slots_.size() * 2 : slots_.size());
            at = locate(key);
        }
        ++used_;
    }
    slots_[at] = Slot{State::Live, key, value};
    ++live_;
}

bool StrMap::get(const std::string& key, int& value) const {
    const Slot& s = slots_[locate(key)];
    if (s.state != State::Live) return false;
    value = s.value;
    return true;
}

bool StrMap::erase(const std::string& key) {
    std::size_t at = locate(key);
    if (slots_[at].state != State::Live) return false;
    slots_[at].state = State::Dead;
    --live_;
    return true;
}

std::vector<std::string> StrMap::keys() const {
    std::vector<std::string> out;
    for (const Slot& s : slots_) {
        if (s.state == State::Live) out.push_back(s.key);
    }
    std::sort(out.begin(), out.end());
    return out;
}

