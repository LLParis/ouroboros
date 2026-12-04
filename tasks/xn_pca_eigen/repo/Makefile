CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/stats.cpp src/eigen.cpp src/pca.cpp

build: build/test_pca

build/test_pca: $(SRC) tests/test_pca.cpp include/dense.hpp include/stats.hpp include/eigen.hpp include/pca.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_pca.cpp -o $@

test: build
	./build/test_pca

.PHONY: build test

