#include "signal.hpp"

#include <utility>

Signal::Signal() : hub_(std::make_shared<Hub>()) {}

Signal::Signal(Signal&& o) = default;

Signal& Signal::operator=(Signal&& o) = default;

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

