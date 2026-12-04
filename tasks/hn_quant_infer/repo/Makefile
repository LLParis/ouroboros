CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/fixedpoint.cpp src/qlinear.cpp src/qbuild.cpp src/qmodel.cpp
HDR = include/fixedpoint.hpp include/qlinear.hpp include/qbuild.hpp include/qmodel.hpp

build: build/test_quant

build/test_quant: $(SRC) $(HDR) tests/test_quant.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_quant.cpp -o $@

test: build
	./build/test_quant

.PHONY: build test
