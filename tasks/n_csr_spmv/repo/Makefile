CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -fopenmp -Iinclude $(EXTRA)

build: build/test_csr

build/test_csr: src/csr.cpp tests/test_csr.cpp include/csr.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/csr.cpp tests/test_csr.cpp -o $@

test: build
	./build/test_csr

.PHONY: build test
