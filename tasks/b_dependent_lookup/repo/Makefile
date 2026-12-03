CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/quant.hpp include/labels.hpp

build: build/test_quant

build/test_quant: tests/test_quant.cpp src/labels.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_quant.cpp src/labels.cpp -o $@

test: build
	./build/test_quant

.PHONY: build test
