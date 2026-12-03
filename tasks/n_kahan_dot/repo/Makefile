CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_accum

build/test_accum: src/accum.cpp tests/test_accum.cpp include/accum.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/accum.cpp tests/test_accum.cpp -o $@

test: build
	./build/test_accum

.PHONY: build test
