CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/opcodes.def include/opcode.hpp include/program.hpp include/assembler.hpp include/vm.hpp include/disasm.hpp
SRCS = src/opcode.cpp src/assembler.cpp src/vm.cpp src/disasm.cpp

build: build/test_machine

build/test_machine: tests/test_machine.cpp $(SRCS) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_machine.cpp $(SRCS) -o $@

test: build
	./build/test_machine

.PHONY: build test
