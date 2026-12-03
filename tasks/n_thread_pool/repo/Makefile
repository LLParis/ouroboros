CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=thread -pthread $(EXTRA)

build: build/test_pool

build/test_pool: src/pool.cpp tests/test_pool.cpp include/pool.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/pool.cpp tests/test_pool.cpp -o $@

test: build
	setarch x86_64 -R ./build/test_pool

.PHONY: build test
