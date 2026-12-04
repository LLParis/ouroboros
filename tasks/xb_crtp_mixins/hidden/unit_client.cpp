#include "client.hpp"

#include "ring.hpp"

namespace {
client::Tally kept;
}

namespace client {

long tallies_made_elsewhere() {
    const Tally first;
    const Tally second(first);
    dsp::Ring<short> ring(2);
    ring.push(1);
    return Tally::total() + static_cast<long>(ring.size()) - 1;
}

long tallies_live_elsewhere() { return Tally::live() + (kept.value == 0 ? 0 : 100); }

}  // namespace client
