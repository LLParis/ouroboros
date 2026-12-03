CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_arena

build/test_arena: src/arena.cpp tests/test_arena.cpp include/arena.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/arena.cpp tests/test_arena.cpp -o $@

test: build
	./build/test_arena

.PHONY: build test

