#pragma once
#include <vector>

#include "model.hpp"

namespace nav {

inline constexpr int kFormatVersion = 2;

// A frame holds one route:
//
//     'R' 'T' | version, one byte | payload size, varint | payload | fixed32
//
// The fixed32 is pack::checksum of the payload bytes and of nothing else.
//
//   A1  pack writes frames of kFormatVersion.
//   A2  unpack reads every version from 1 up to kFormatVersion; how the
//       payloads differ is described in include/model.hpp. Any other version
//       number is pack::Malformed.
//   A3  Wrong first two bytes, and a checksum that does not match the
//       payload, are pack::Malformed.
//   A4  Input that stops before the frame is complete is pack::Truncated,
//       wherever it stops.
//   A5  The payload size is binding: a payload with bytes left over after its
//       route is pack::Malformed.
//   A6  unpack takes exactly one frame, and bytes after it are
//       pack::Malformed. unpack_all takes any number of frames back to back,
//       none included, and returns their routes in order.
pack::Bytes pack(const Route& route);
Route unpack(const pack::Bytes& bytes);
std::vector<Route> unpack_all(const pack::Bytes& bytes);

}  // namespace nav
