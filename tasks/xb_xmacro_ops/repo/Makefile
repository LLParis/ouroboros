CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/op_table.def include/ops.hpp include/vm.hpp include/tools.hpp
SOURCES = src/tools.cpp src/vm.cpp src/ops.cpp

build: build/test_vm

build/test_vm: tests/test_vm.cpp $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_vm.cpp $(SOURCES) -o $@

test: build
	./build/test_vm

.PHONY: build test
