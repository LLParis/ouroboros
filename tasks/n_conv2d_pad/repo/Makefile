CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_conv2d

build/test_conv2d: src/conv2d.cpp tests/test_conv2d.cpp include/conv2d.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/conv2d.cpp tests/test_conv2d.cpp -o $@

test: build
	./build/test_conv2d

.PHONY: build test
