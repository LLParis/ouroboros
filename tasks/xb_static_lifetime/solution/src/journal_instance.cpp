#include "journal.hpp"

namespace life {

Journal& journal() {
    static Journal& instance = *new Journal;
    return instance;
}

}  // namespace life
