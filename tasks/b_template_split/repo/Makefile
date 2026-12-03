CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_series

build/test_series: tests/test_series.cpp src/series.cpp include/series.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_series.cpp src/series.cpp -o $@

test: build
	./build/test_series

.PHONY: build test
