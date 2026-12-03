CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_lru

build/test_lru: src/lru.cpp tests/test_lru.cpp include/lru.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/lru.cpp tests/test_lru.cpp -o $@

test: build
	./build/test_lru

.PHONY: build test
