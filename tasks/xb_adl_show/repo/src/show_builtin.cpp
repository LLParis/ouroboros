#include "show_builtin.hpp"

#include <cstdio>

namespace show {

namespace {

const char* const kRealFormat = "%g";

void append(std::string& out, double value) {
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, kRealFormat, value);
    out += buffer;
}

}  // namespace

namespace detail {

void append_signed(std::string& out, long long value) { out += std::to_string(value); }

void append_unsigned(std::string& out, unsigned long long value) { out += std::to_string(value); }

}  // namespace detail

void append(std::string& out, bool value) { out += value ? "true" : "false"; }

void append(std::string& out, char value) { out += value; }

void append(std::string& out, int value) { detail::append_signed(out, value); }


void append(std::string& out, const std::string& value) { out += value; }

}  // namespace show
