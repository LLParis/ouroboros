CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_lru_cache

build/test_lru_cache: src/counted.cpp tests/test_lru_cache.cpp include/lru_cache.hpp include/counted.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/counted.cpp tests/test_lru_cache.cpp -o $@

test: build
	./build/test_lru_cache

.PHONY: build test

