CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_grid

build/libgrid.a: src/grid.cpp include/grid.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c src/grid.cpp -o build/grid.o
	ar rcs $@ build/grid.o

build/test_grid: tests/test_grid.cpp include/grid.hpp build/libgrid.a
	$(CXX) $(CXXFLAGS) tests/test_grid.cpp -Lbuild -lgrid -o $@

test: build
	./build/test_grid

.PHONY: build test
