CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_lu

build/test_lu: src/lu.cpp tests/test_lu.cpp include/lu.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/lu.cpp tests/test_lu.cpp -o $@

test: build
	./build/test_lu

.PHONY: build test
