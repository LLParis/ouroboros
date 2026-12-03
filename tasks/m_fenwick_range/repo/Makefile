CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_fenwick

build/test_fenwick: src/fenwick.cpp tests/test_fenwick.cpp include/fenwick.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/fenwick.cpp tests/test_fenwick.cpp -o $@

test: build
	./build/test_fenwick

.PHONY: build test

