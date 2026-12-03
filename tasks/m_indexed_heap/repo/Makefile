CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_heap

build/test_heap: src/indexed_heap.cpp tests/test_heap.cpp include/indexed_heap.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/indexed_heap.cpp tests/test_heap.cpp -o $@

test: build
	./build/test_heap

.PHONY: build test

