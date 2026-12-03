CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/shapes.hpp include/textkit.hpp

build: build/test_shapes

build/test_shapes: tests/test_shapes.cpp src/shapes.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_shapes.cpp src/shapes.cpp -o $@

test: build
	./build/test_shapes

.PHONY: build test
