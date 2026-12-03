#include "wire.hpp"
#include "record.hpp"
#include "clients.hpp"

Layout layout_c() { return LAYOUT_OF_RECORD; }
std::size_t trailer_size_c() { return sizeof(WireTrailer); }
