CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/pack/pack.hpp include/pack/abi.hpp
OBJS = build/codec_v1.o build/codec_v2.o

build: build/test_pack

build/%.o: src/%.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/test_pack: tests/test_pack.cpp $(OBJS) $(HEADERS)
	$(CXX) $(CXXFLAGS) tests/test_pack.cpp $(OBJS) -o $@

test: build
	./build/test_pack

.PHONY: build test
