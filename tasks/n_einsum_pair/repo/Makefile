CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_einsum

build/test_einsum: src/einsum.cpp tests/test_einsum.cpp include/einsum.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/einsum.cpp tests/test_einsum.cpp -o $@

test: build
	./build/test_einsum

.PHONY: build test
