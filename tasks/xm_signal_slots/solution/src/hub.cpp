#include "hub.hpp"

#include <stdexcept>
#include <utility>

Hub::Id Hub::connect(Handler handler, bool once) {
    if (!handler) throw std::invalid_argument("Hub::connect: empty handler");
    Id id = next_id_++;
    Slot slot{id, std::move(handler), once, true};
    if (depth_ > 0) pending_.push_back(std::move(slot));
    else slots_.push_back(std::move(slot));
    ++live_;
    return id;
}

bool Hub::disconnect(Id id) {
    for (std::size_t i = 0; i < slots_.size(); ++i) {
        if (slots_[i].id != id || !slots_[i].connected) continue;
        if (depth_ > 0) slots_[i].connected = false;
        else slots_.erase(slots_.begin() + static_cast<std::ptrdiff_t>(i));
        --live_;
        return true;
    }
    for (std::size_t i = 0; i < pending_.size(); ++i) {
        if (pending_[i].id != id) continue;
        pending_.erase(pending_.begin() + static_cast<std::ptrdiff_t>(i));
        --live_;
        return true;
    }
    return false;
}

bool Hub::is_connected(Id id) const noexcept {
    for (const Slot& s : slots_) {
        if (s.id == id) return s.connected;
    }
    for (const Slot& s : pending_) {
        if (s.id == id) return true;
    }
    return false;
}

void Hub::settle() {
    std::size_t kept = 0;
    for (std::size_t i = 0; i < slots_.size(); ++i) {
        if (!slots_[i].connected) continue;
        if (kept != i) slots_[kept] = std::move(slots_[i]);
        ++kept;
    }
    slots_.erase(slots_.begin() + static_cast<std::ptrdiff_t>(kept), slots_.end());
    for (Slot& s : pending_) slots_.push_back(std::move(s));
    pending_.clear();
}

void Hub::emit(int value) {
    struct Running {
        Hub& h;
        explicit Running(Hub& hub) : h(hub) { ++h.depth_; }
        ~Running() {
            if (--h.depth_ == 0) h.settle();
        }
    } running(*this);
    std::size_t count = slots_.size();
    for (std::size_t i = 0; i < count && i < slots_.size(); ++i) {
        if (!slots_[i].connected) continue;
        if (slots_[i].once) {
            slots_[i].connected = false;
            --live_;
        }
        slots_[i].fn(value);
    }
}

