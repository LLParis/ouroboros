CC = gcc
CXX = g++
CFLAGS = -std=c11 -O1 -g -I../include
CXXFLAGS = -std=c++20 -O1 -g -I../include -I../tests

test:
	make -C .. build
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp second_unit.cpp -L../build -lreport -lutil -o out/test_hidden
	./out/test_hidden

.PHONY: test
