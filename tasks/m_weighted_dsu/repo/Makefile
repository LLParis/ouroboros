CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_dsu

build/test_dsu: src/weighted_dsu.cpp tests/test_dsu.cpp include/weighted_dsu.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/weighted_dsu.cpp tests/test_dsu.cpp -o $@

test: build
	./build/test_dsu

.PHONY: build test

