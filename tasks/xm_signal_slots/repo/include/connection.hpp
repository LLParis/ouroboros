#pragma once
#include <memory>

#include "hub.hpp"

// A handle for one connected handler. It does not keep the signal alive.
//
// - A default-constructed Connection holds nothing.
// - connected() is true exactly when the handler it holds is still connected
//   to a signal that still exists. It turns false when the handler is
//   disconnected by any means (through this handle, by id, as a one-shot that
//   was called, or because its signal's handlers were dropped) and when the
//   signal is destroyed.
// - disconnect() disconnects the handler if it is still connected and
//   returns whether it did; afterwards the handle holds nothing.
// - release() makes the handle hold nothing without disconnecting, and
//   returns the handler's id (0 when it held nothing).
// - The destructor disconnects whatever the handle still holds. A handle
//   whose signal is gone, or that holds nothing, does nothing.
// - Move-only. A moved-from handle holds nothing. Move assignment first
//   disconnects what the target held, then takes over the source. Moving a
//   handle onto itself changes nothing.
class Connection {
public:
    Connection() noexcept = default;
    Connection(std::weak_ptr<Hub> hub, Hub::Id id) noexcept;
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    Connection(Connection&& o) noexcept;
    Connection& operator=(Connection&& o) noexcept;
    ~Connection();

    bool connected() const noexcept;
    bool disconnect();
    Hub::Id release() noexcept;
    // The id of the handler held, 0 when holding nothing.
    Hub::Id id() const noexcept { return id_; }

private:
    std::weak_ptr<Hub> hub_;
    Hub::Id id_ = 0;
};

