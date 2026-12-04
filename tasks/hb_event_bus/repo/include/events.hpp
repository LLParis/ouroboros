#pragma once
#include <functional>
#include <string>

struct Event {
    std::string topic;
    int value = 0;
};

using Handler = std::function<void(const Event&)>;

// ---------------------------------------------------------------------------
// Delivery rules of the bus
//
//   E1  An event goes to every subscription whose pattern matches its topic.
//       Subscriptions of higher priority are served first, and subscriptions
//       of equal priority in the order in which they were made.
//   E2  A pattern is one of three things. A plain topic matches that topic
//       and no other. "*" matches every topic. "<prefix>.*" matches the
//       topics that consist of the prefix, a dot, and at least one more
//       character: "net.*" matches "net.up" and "net.link.down" and matches
//       neither "net" nor "network.up".
//   E3  A handler may publish. An event published while another is being
//       delivered is not delivered inside that delivery: it waits until the
//       current event has been served to all of its subscriptions, and
//       waiting events are then delivered one after another in the order in
//       which they were published.
//   E4  A handler may cancel subscriptions, its own included. A cancelled
//       subscription is served nothing from that moment on, and that covers
//       the event that is being delivered when the cancellation happens.
//   E5  A handler may subscribe. A subscription made while an event is being
//       delivered is not served that event. It is served the events that
//       follow, waiting ones included.
//   E6  publish returns the number of subscriptions the event was served to
//       by the time publish returns. For an event that has to wait (E3) that
//       number is 0.
//   E7  An exception thrown by a handler leaves publish. Events that were
//       waiting at that moment are dropped, and the bus works normally
//       afterwards.
//   E8  A subscription ends when its handle is cancelled, destroyed or
//       assigned to (include/bus.hpp), and never in any other way while the
//       bus exists.
// ---------------------------------------------------------------------------
