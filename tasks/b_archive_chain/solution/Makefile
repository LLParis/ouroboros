CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -Ibuild/gen $(EXTRA)
CORE_OBJS = build/registry.o build/checksum.o
CODEC_OBJS = build/hex.o build/text_codecs.o build/compat.o
LINK_LIBS = -Lbuild -Wl,--whole-archive -lcodecs -Wl,--no-whole-archive -lcore

build: build/codec_tool build/test_codecs

build/%.o: src/%.cpp include/codec.hpp Makefile
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/main.o: build/gen/build_info.h

build/gen/build_info.h: VERSION
	mkdir -p build/gen
	echo '#define TOOL_VERSION "'`cat VERSION`'"' > $@

build/libcore.a: $(CORE_OBJS)
	ar rcs $@ $^

build/libcodecs.a: $(CODEC_OBJS)
	ar rcs $@ $^

build/codec_tool: build/main.o build/libcore.a build/libcodecs.a Makefile
	$(CXX) $(CXXFLAGS) build/main.o $(LINK_LIBS) -o $@

build/test_codecs: tests/test_codecs.cpp include/codec.hpp build/libcore.a build/libcodecs.a Makefile
	$(CXX) $(CXXFLAGS) tests/test_codecs.cpp $(LINK_LIBS) -o $@

test: build
	./build/test_codecs

.PHONY: build test
