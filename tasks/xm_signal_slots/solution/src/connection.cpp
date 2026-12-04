#include "connection.hpp"

#include <utility>

Connection::Connection(std::weak_ptr<Hub> hub, Hub::Id id) noexcept : hub_(std::move(hub)), id_(id) {}

Connection::Connection(Connection&& o) noexcept : hub_(std::move(o.hub_)), id_(o.id_) {
    o.hub_.reset();
    o.id_ = 0;
}

Connection& Connection::operator=(Connection&& o) noexcept {
    if (this != &o) {
        disconnect();
        hub_ = std::move(o.hub_);
        id_ = o.id_;
        o.hub_.reset();
        o.id_ = 0;
    }
    return *this;
}

Connection::~Connection() { disconnect(); }

bool Connection::connected() const noexcept {
    if (id_ == 0) return false;
    std::shared_ptr<Hub> hub = hub_.lock();
    return hub && hub->is_connected(id_);
}

bool Connection::disconnect() {
    bool done = false;
    if (id_ != 0) {
        if (std::shared_ptr<Hub> hub = hub_.lock()) done = hub->disconnect(id_);
    }
    hub_.reset();
    id_ = 0;
    return done;
}

Hub::Id Connection::release() noexcept {
    Hub::Id id = id_;
    hub_.reset();
    id_ = 0;
    return id;
}

