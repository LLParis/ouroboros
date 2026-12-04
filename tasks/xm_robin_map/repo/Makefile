CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_robin_map

build/test_robin_map: src/counted.cpp tests/test_robin_map.cpp include/robin_map.hpp include/slot_table.hpp include/counted.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/counted.cpp tests/test_robin_map.cpp -o $@

test: build
	./build/test_robin_map

.PHONY: build test

