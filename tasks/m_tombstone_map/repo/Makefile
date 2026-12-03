CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_map

build/test_map: src/strmap.cpp tests/test_map.cpp include/strmap.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/strmap.cpp tests/test_map.cpp -o $@

test: build
	./build/test_map

.PHONY: build test

