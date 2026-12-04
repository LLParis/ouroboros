#include "report.hpp"

std::string describe_with_only_report() {
    metrics::Store store;
    for (long value = 1; value <= 5; ++value) store.record("x", value * value);
    return metrics::describe(*store.find("x"));
}
