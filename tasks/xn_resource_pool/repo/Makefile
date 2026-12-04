CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=thread -pthread $(EXTRA)
SRC = src/resource_pool.cpp src/lease.cpp

build: build/test_pool

build/test_pool: $(SRC) tests/test_pool.cpp include/resource_pool.hpp include/lease.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_pool.cpp -o $@

test: build
	setarch x86_64 -R ./build/test_pool

.PHONY: build test

