#pragma once
#include <cstdint>
#include <string>
#include <vector>

#define CODEC_SEPARATOR ":"

using CodecFn = std::string (*)(const std::string&);

// A codec adds itself to the registry at program start by defining a Registrar at
// namespace scope in its source file.
struct Registrar {
    Registrar(const char* name, CodecFn fn);
};

CodecFn find_codec(const std::string& name);          // nullptr if there is no such codec
std::vector<std::string> codec_names();               // every codec, sorted
std::string describe_codec(const std::string& name);  // name + CODEC_SEPARATOR + hex_digest(name)

std::uint32_t checksum(const std::string& text);      // 32-bit FNV-1a
std::string hex_digest(const std::string& text);      // checksum as 8 lower-case hex digits
std::string hex_upper(const std::string& text);       // checksum as 8 upper-case hex digits
