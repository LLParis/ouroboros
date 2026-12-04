CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
SRCS = ../src/opcode.cpp ../src/assembler.cpp ../src/vm.cpp ../src/disasm.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp $(SRCS) -o out/test_hidden
	./out/test_hidden

.PHONY: test
