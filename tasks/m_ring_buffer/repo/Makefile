CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_ring

build/test_ring: src/history.cpp tests/test_ring.cpp include/ring.hpp include/history.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/history.cpp tests/test_ring.cpp -o $@

test: build
	./build/test_ring

.PHONY: build test

