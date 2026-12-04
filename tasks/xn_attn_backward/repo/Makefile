CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/softmax.cpp src/attention.cpp src/block.cpp

build: build/test_attn

build/test_attn: $(SRC) tests/test_attn.cpp include/mat.hpp include/softmax.hpp include/attention.hpp include/block.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_attn.cpp -o $@

test: build
	./build/test_attn

.PHONY: build test

