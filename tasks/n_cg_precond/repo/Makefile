CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/cg.cpp src/tridiag.cpp

build: build/test_cg

build/test_cg: $(SRC) tests/test_cg.cpp include/cg.hpp include/tridiag.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_cg.cpp -o $@

test: build
	./build/test_cg

.PHONY: build test
