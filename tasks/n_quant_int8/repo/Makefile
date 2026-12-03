CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_quant8

build/test_quant8: src/quant8.cpp tests/test_quant8.cpp include/quant8.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/quant8.cpp tests/test_quant8.cpp -o $@

test: build
	./build/test_quant8

.PHONY: build test
