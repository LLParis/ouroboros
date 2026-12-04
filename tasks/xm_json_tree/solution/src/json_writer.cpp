#include "json_writer.hpp"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {

void write_string(std::string& out, const std::string& s) {
    out.push_back('"');
    for (char ch : s) {
        unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\t': out += "\\t"; break;
            case '\n': out += "\\n"; break;
            case '\f': out += "\\f"; break;
            case '\r': out += "\\r"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(ch);
                }
        }
    }
    out.push_back('"');
}

void write_number(std::string& out, double v) {
    if (!std::isfinite(v)) throw std::invalid_argument("to_json: number is not finite");
    char buf[64];
    if (v == std::floor(v) && std::fabs(v) < 9007199254740992.0) {
        std::snprintf(buf, sizeof(buf), "%.0f", v);
        out += buf;
        return;
    }
    auto res = std::to_chars(buf, buf + sizeof(buf), v);
    out.append(buf, res.ptr);
}

void write_value(std::string& out, const Value& v) {
    switch (v.kind) {
        case Value::Kind::Null: out += "null"; break;
        case Value::Kind::Bool: out += v.boolean ? "true" : "false"; break;
        case Value::Kind::Number: write_number(out, v.number); break;
        case Value::Kind::String: write_string(out, v.string); break;
        case Value::Kind::Array:
            out.push_back('[');
            for (std::size_t i = 0; i < v.items.size(); ++i) {
                if (i) out.push_back(',');
                write_value(out, v.items[i]);
            }
            out.push_back(']');
            break;
        case Value::Kind::Object:
            out.push_back('{');
            for (std::size_t i = 0; i < v.members.size(); ++i) {
                if (i) out.push_back(',');
                write_string(out, v.members[i].first);
                out.push_back(':');
                write_value(out, v.members[i].second);
            }
            out.push_back('}');
            break;
    }
}

}  // namespace

std::string to_json(const Value& v) {
    std::string out;
    write_value(out, v);
    return out;
}

