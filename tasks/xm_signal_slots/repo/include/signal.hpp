#pragma once
#include <cstddef>
#include <memory>

#include "connection.hpp"
#include "hub.hpp"

// A signal: handlers connect to it and emit(value) calls them. All handler
// rules are the ones stated in hub.hpp.
//
// - connect and connect_once return the handler's id; connect_scoped returns
//   a Connection that disconnects the handler when it is destroyed.
// - Destroying a signal destroys its handlers; Connections to it then hold a
//   handler that is no longer connected. A signal must not be destroyed or
//   assigned to while it is emitting.
// - A move-constructed signal has the source's handlers, ids and Connections:
//   everything that referred to the source's handlers now works through the
//   new signal. The source is left as a new, empty, fully usable signal.
// - Move assignment first drops the target's handlers (as destroying it
//   would), then does the same. Moving a signal onto itself changes nothing.
class Signal {
public:
    using Handler = Hub::Handler;
    using Id = Hub::Id;

    Signal();
    ~Signal() = default;
    Signal(const Signal&) = delete;
    Signal& operator=(const Signal&) = delete;
    Signal(Signal&& o);
    Signal& operator=(Signal&& o);

    Id connect(Handler handler);
    Id connect_once(Handler handler);
    Connection connect_scoped(Handler handler);
    bool disconnect(Id id);
    void emit(int value);

    std::size_t size() const noexcept;
    bool emitting() const noexcept;

private:
    std::shared_ptr<Hub> hub_;
};

