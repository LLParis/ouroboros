CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_tensor

build/test_tensor: src/tensor.cpp tests/test_tensor.cpp include/tensor.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/tensor.cpp tests/test_tensor.cpp -o $@

test: build
	./build/test_tensor

.PHONY: build test
