CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_trie

build/test_trie: src/byte_trie.cpp tests/test_trie.cpp include/byte_trie.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/byte_trie.cpp tests/test_trie.cpp -o $@

test: build
	./build/test_trie

.PHONY: build test

