CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_btree

build/test_btree: src/btree_map.cpp tests/test_btree.cpp include/btree_map.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/btree_map.cpp tests/test_btree.cpp -o $@

test: build
	./build/test_btree

.PHONY: build test

