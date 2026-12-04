CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

SRCS = src/grid.cpp src/grid_ops.cpp src/grid_view.cpp
HDRS = include/grid.hpp include/grid_ops.hpp include/grid_view.hpp

build: build/test_grid_view

build/test_grid_view: $(SRCS) tests/test_grid_view.cpp $(HDRS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) tests/test_grid_view.cpp -o $@

test: build
	./build/test_grid_view

.PHONY: build test

