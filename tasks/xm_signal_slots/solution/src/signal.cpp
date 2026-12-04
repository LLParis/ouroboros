#include "signal.hpp"

#include <utility>

Signal::Signal() : hub_(std::make_shared<Hub>()) {}

Signal::Signal(Signal&& o) : hub_(std::move(o.hub_)) { o.hub_ = std::make_shared<Hub>(); }

Signal& Signal::operator=(Signal&& o) {
    if (this != &o) {
        std::shared_ptr<Hub> fresh = std::make_shared<Hub>();
        hub_ = std::move(o.hub_);
        o.hub_ = std::move(fresh);
    }
    return *this;
}

Signal::Id Signal::connect(Handler handler) { return hub_->connect(std::move(handler), false); }

Signal::Id Signal::connect_once(Handler handler) { return hub_->connect(std::move(handler), true); }

Connection Signal::connect_scoped(Handler handler) {
    Id id = hub_->connect(std::move(handler), false);
    return Connection(hub_, id);
}

bool Signal::disconnect(Id id) { return hub_->disconnect(id); }

void Signal::emit(int value) { hub_->emit(value); }

std::size_t Signal::size() const noexcept { return hub_->size(); }

bool Signal::emitting() const noexcept { return hub_->emitting(); }

