#pragma once
#include <cstddef>
#include <string>

#include "codec.hpp"
#include "geometry.hpp"

// The Codecs of the geometry types. They meet the contract in codec.hpp.
//
//   geo::Point  kind "point". "(<x>;<y>)" with both numbers in the form "number",
//               for example "(3;-4)".
//   geo::Rect   kind "rect". "<low>-<high>" with both corners in the form "point",
//               for example "(0;0)-(640;480)".

namespace wire {

template <>
struct Codec<geo::Point> {
    static constexpr const char* kind = "point";

    static std::string encode(const geo::Point& value) {
        return "(" + Codec<int>::encode(value.x) + ";" + Codec<int>::encode(value.y) + ")";
    }

    static bool decode(const std::string& text, geo::Point& out) {
        if (text.size() < 2 || text.front() != '(' || text.back() != ')') return false;
        const std::size_t semi = text.find(';');
        if (semi == std::string::npos) return false;
        geo::Point value;
        if (!Codec<int>::decode(text.substr(1, semi - 1), value.x)) return false;
        if (!Codec<int>::decode(text.substr(semi + 1, text.size() - semi - 2), value.y)) return false;
        out = value;
        return true;
    }
};

template <>
struct Codec<geo::Rect> {
    static constexpr const char* kind = "rect";

    static std::string encode(const geo::Rect& value) {
        return Codec<geo::Point>::encode(value.low) + "-" + Codec<geo::Point>::encode(value.high);
    }

    static bool decode(const std::string& text, geo::Rect& out) {
        const std::size_t joint = text.find(")-(");
        if (joint == std::string::npos) return false;
        geo::Rect value;
        if (!Codec<geo::Point>::decode(text.substr(0, joint + 1), value.low)) return false;
        if (!Codec<geo::Point>::decode(text.substr(joint + 2), value.high)) return false;
        out = value;
        return true;
    }
};

}  // namespace wire
