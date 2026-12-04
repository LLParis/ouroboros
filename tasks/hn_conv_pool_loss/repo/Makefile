CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/conv.cpp src/pool.cpp src/loss.cpp src/net.cpp
HDR = include/tensor4.hpp include/conv.hpp include/pool.hpp include/loss.hpp include/net.hpp

build: build/test_net

build/test_net: $(SRC) $(HDR) tests/test_net.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_net.cpp -o $@

test: build
	./build/test_net

.PHONY: build test
