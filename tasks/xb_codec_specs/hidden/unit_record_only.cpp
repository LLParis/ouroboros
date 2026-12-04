#include "record.hpp"

std::string record_only_dump() {
    wire::Record record;
    record.set_text("t", "two\nlines");
    record.set_flag("f", false);
    record.set("list", std::vector<std::string>{"a,b", "c"});
    record.set("n", static_cast<signed char>(-3));
    return record.dump();
}
