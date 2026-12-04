CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=thread -pthread $(EXTRA)
SRC = src/lru_index.cpp src/flight.cpp src/once_cache.cpp
HDR = include/lru_index.hpp include/flight.hpp include/once_cache.hpp

build: build/test_cache

build/test_cache: $(SRC) $(HDR) tests/test_cache.cpp tests/stall_guard.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_cache.cpp -o $@

test: build
	setarch x86_64 -R ./build/test_cache

.PHONY: build test
