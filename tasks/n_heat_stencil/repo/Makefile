CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -fopenmp -Iinclude $(EXTRA)

build: build/test_heat

build/test_heat: src/heat.cpp tests/test_heat.cpp include/heat.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/heat.cpp tests/test_heat.cpp -o $@

test: build
	./build/test_heat

.PHONY: build test
