CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_fixed

build/test_fixed: tests/test_fixed.cpp src/fixed.cpp include/fixed.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_fixed.cpp src/fixed.cpp -o $@

test: build
	./build/test_fixed

.PHONY: build test
