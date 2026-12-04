#include "journal.hpp"

namespace life {

Journal& journal() {
    static Journal instance;
    return instance;
}

}  // namespace life
