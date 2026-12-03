CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_varint

build/test_varint: src/varint.cpp tests/test_varint.cpp include/varint.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/varint.cpp tests/test_varint.cpp -o $@

test: build
	./build/test_varint

.PHONY: build test

