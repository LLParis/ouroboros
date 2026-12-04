#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

// The handler list behind a Signal. emit(value) calls the connected handlers
// in the order they were connected.
//
// - connect returns a fresh id (never 0, never reused) and throws
//   std::invalid_argument for an empty handler (nothing is connected then).
// - disconnect(id) returns true when it disconnected a connected handler,
//   false for an id that was never issued or is not connected any more.
// - is_connected(id) is true exactly while disconnect(id) would return true.
// - size() is the number of connected handlers. It changes the moment a
//   handler is connected or disconnected, also while an emit is running.
//
// Handlers may call connect, disconnect and emit on the hub that is calling
// them. An emit is "running" from its call until it returns or throws; nested
// emits are allowed.
// - A handler connected while any emit is running is not called by an emit
//   that is running, nor by one that starts before the outermost running emit
//   has finished. Every emit after that calls it.
// - A handler disconnected while an emit is running is not called again by
//   any emit, including running ones that have not reached it yet. This holds
//   for a handler that disconnects itself and for one that was connected
//   during the same emit.
// - The other handlers are each called exactly once per emit, in connection
//   order, no matter what the handlers do to the list.
// - A one-shot handler (once == true) is called at most once in its life: it
//   counts as disconnected from the moment an emit picks it to be called,
//   before its code runs.
// - A handler's callable is neither moved nor destroyed while it is being
//   called. If it stops being connected while an emit is running, it is
//   destroyed by the time the outermost running emit has finished. If it is
//   disconnected while no emit is running, it is destroyed before disconnect
//   returns.
// - If a handler throws, that emit calls no further handlers and passes the
//   exception on. The hub is then in the same state as if that emit had
//   finished normally.
class Hub {
public:
    using Handler = std::function<void(int)>;
    using Id = std::uint64_t;

    Id connect(Handler handler, bool once);
    bool disconnect(Id id);
    bool is_connected(Id id) const noexcept;
    void emit(int value);

    std::size_t size() const noexcept { return live_; }
    bool emitting() const noexcept { return depth_ > 0; }

private:
    struct Slot {
        Id id;
        Handler fn;
        bool once;
        bool connected;
    };

    void settle();

    std::vector<Slot> slots_;
    std::vector<Slot> pending_;  // connected while an emit was running
    Id next_id_ = 1;
    std::size_t live_ = 0;
    int depth_ = 0;  // emits running
};

