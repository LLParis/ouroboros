#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

#include "mini_test.hpp"

static std::string run(const std::string& args) {
    std::string out;
    FILE* p = popen(("../build/codec_tool " + args + " 2>&1").c_str(), "r");
    if (!p) return out;
    char buf[256];
    while (std::fgets(buf, sizeof buf, p)) out += buf;
    pclose(p);
    return out;
}

static std::string digest(const std::string& text, const char* format) {
    std::uint32_t h = 2166136261u;
    for (unsigned char c : text) h = (h ^ c) * 16777619u;
    char buf[16];
    std::snprintf(buf, sizeof buf, format, h);
    return buf;
}

static int rebuild() {
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    return std::system("make -C .. build > out/rebuild.log 2>&1");
}

TEST(tool_lists_every_codec) { CHECK(run("list") == "hex\nrev\nrot13\n"); }

TEST(tool_encodes_with_each_codec) {
    CHECK(run("encode hex AZ") == "415a\n");
    CHECK(run("encode rev abcd") == "dcba\n");
    CHECK(run("encode rot13 Hello") == "Uryyb\n");
}

TEST(tool_describe_is_lower_case) {
    for (const std::string name : {"hex", "rev", "rot13"}) {
        CHECK(run("describe " + name) == name + ":" + digest(name, "%08x") + "\n");
    }
}

TEST(tool_upper_is_upper_case) {
    for (const std::string text : {"hex", "rev", "rot13"}) {
        CHECK(run("upper " + text) == digest(text, "%08X") + "\n");
    }
}

TEST(tool_reports_version_file) { CHECK(run("version") == "1.4.0\n"); }

TEST(both_libraries_are_built) {
    CHECK(std::ifstream("../build/libcore.a").good());
    CHECK(std::ifstream("../build/libcodecs.a").good());
}

TEST(rebuild_after_version_change) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    std::ofstream("../VERSION") << "9.9.9\n";
    CHECK_EQ(rebuild(), 0);
    CHECK(run("version") == "9.9.9\n");
}

TEST(rebuild_after_header_change) {
    std::ifstream in("../include/codec.hpp");
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    const std::string from = "#define CODEC_SEPARATOR \":\"";
    const std::size_t at = text.find(from);
    CHECK(at != std::string::npos);
    text.replace(at, from.size(), "#define CODEC_SEPARATOR \"=\"");
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    std::ofstream("../include/codec.hpp") << text;
    CHECK_EQ(rebuild(), 0);
    CHECK(run("describe rev") == "rev=" + digest("rev", "%08x") + "\n");
}

TEST_MAIN
