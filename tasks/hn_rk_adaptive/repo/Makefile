CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/rk_step.cpp src/controller.cpp src/integrate.cpp
HDR = include/ode_types.hpp include/rk_step.hpp include/controller.hpp include/integrate.hpp

build: build/test_ode

build/test_ode: $(SRC) $(HDR) tests/test_ode.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_ode.cpp -o $@

test: build
	./build/test_ode

.PHONY: build test
