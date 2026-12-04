// kv_tool version          prints "kv <version> (base <version of libbase.a>)"
// kv_tool limit            prints the longest key this program accepts
// kv_tool formats          prints the exporter names separated by spaces
// kv_tool demo <format>    prints a small store in that format
#include <cstdio>
#include <string>

#include "query.hpp"
#include "store.hpp"

int main(int argc, char** argv) {
    const std::string command = argc > 1 ? argv[1] : "";
    if (command == "version") {
        std::printf("kv %s (base %s)\n", KV_VERSION, kv::built_version().c_str());
        return 0;
    }
    if (command == "limit") {
        std::printf("%d\n", kv::kMaxKey);
        return kv::kMaxKey == kv::Store::max_key() && kv::kMaxKey == kv::built_max_key() ? 0 : 1;
    }
    if (command == "formats") {
        std::printf("%s\n", kv::join(kv::exporter_names(), " ").c_str());
        return 0;
    }
    if (command == "demo" && argc > 2) {
        kv::Store store;
        store.put("alpha", "1");
        store.put("beta", "two, three");
        store.put("gamma", "say \"hi\"");
        std::printf("%s\n", store.snapshot(argv[2]).c_str());
        return 0;
    }
    std::fprintf(stderr, "usage: kv_tool version|limit|formats|demo <format>\n");
    return 2;
}
