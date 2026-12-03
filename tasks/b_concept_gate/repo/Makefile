CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_encode

build/test_encode: tests/test_encode.cpp src/encode.cpp include/encode.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_encode.cpp src/encode.cpp -o $@

test: build
	./build/test_encode

.PHONY: build test
