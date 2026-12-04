CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_deque

build/test_deque: src/tracked.cpp tests/test_deque.cpp include/chunked_deque.hpp include/chunk_map.hpp include/tracked.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/tracked.cpp tests/test_deque.cpp -o $@

test: build
	./build/test_deque

.PHONY: build test

