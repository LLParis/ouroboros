#include "quota.hpp"

std::string audit_line() {
    return std::to_string(Counted<Batch>::alive()) + " of " + std::to_string(Counted<Batch>::created()) +
           " batches alive, next serial " + std::to_string(Serials::peek());
}
