CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/grid_ops.cpp src/transfer.cpp src/vcycle.cpp
HDR = include/grid_ops.hpp include/transfer.hpp include/vcycle.hpp

build: build/test_multigrid

build/test_multigrid: $(SRC) $(HDR) tests/test_multigrid.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_multigrid.cpp -o $@

test: build
	./build/test_multigrid

.PHONY: build test
