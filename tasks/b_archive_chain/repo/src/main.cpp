#include <cstdio>
#include <string>

#include "build_info.h"
#include "codec.hpp"

int main(int argc, char** argv) {
    const std::string cmd = argc > 1 ? argv[1] : "";
    if (cmd == "version") {
        std::puts(TOOL_VERSION);
    } else if (cmd == "list") {
        for (const std::string& name : codec_names()) std::puts(name.c_str());
    } else if (cmd == "upper" && argc > 2) {
        std::puts(hex_upper(argv[2]).c_str());
    } else if (cmd == "describe" && argc > 2) {
        std::puts(describe_codec(argv[2]).c_str());
    } else if (cmd == "encode" && argc > 3) {
        CodecFn fn = find_codec(argv[2]);
        if (!fn) return 1;
        std::puts(fn(argv[3]).c_str());
    } else {
        std::puts("usage: codec_tool version | list | upper TEXT | describe NAME | encode NAME TEXT");
        return 2;
    }
    return 0;
}
