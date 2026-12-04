CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/shape.cpp src/tensor.cpp src/ops.cpp src/grad.cpp

build: build/test_tensor

build/test_tensor: $(SRC) tests/test_tensor.cpp include/shape.hpp include/tensor.hpp include/ops.hpp include/grad.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_tensor.cpp -o $@

test: build
	./build/test_tensor

.PHONY: build test

