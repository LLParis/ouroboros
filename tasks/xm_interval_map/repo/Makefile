CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)
SRC = src/interval_map.cpp src/address_space.cpp

build: build/test_intervals

build/test_intervals: $(SRC) tests/test_intervals.cpp include/interval_map.hpp include/address_space.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_intervals.cpp -o $@

test: build
	./build/test_intervals

.PHONY: build test

