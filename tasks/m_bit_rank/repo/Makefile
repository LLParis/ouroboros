CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_bits

build/test_bits: src/bit_seq.cpp tests/test_bits.cpp include/bit_seq.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/bit_seq.cpp tests/test_bits.cpp -o $@

test: build
	./build/test_bits

.PHONY: build test

