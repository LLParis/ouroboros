CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/cholesky.cpp src/kalman.cpp src/model.cpp

build: build/test_kalman

build/test_kalman: $(SRC) tests/test_kalman.cpp include/smallmat.hpp include/cholesky.hpp include/kalman.hpp include/model.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_kalman.cpp -o $@

test: build
	./build/test_kalman

.PHONY: build test

