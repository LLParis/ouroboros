CC = gcc
CXX = g++
CFLAGS = -std=c11 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_mathkit

build/mathkit.o: src/mathkit.c include/mathkit.h
	mkdir -p build
	$(CC) $(CFLAGS) -c src/mathkit.c -o $@

build/notes.o: src/notes.cpp include/mathkit.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c src/notes.cpp -o $@

build/test_mathkit: tests/test_mathkit.cpp include/mathkit.h build/mathkit.o build/notes.o
	$(CXX) $(CXXFLAGS) tests/test_mathkit.cpp build/mathkit.o build/notes.o -o $@

test: build
	./build/test_mathkit

.PHONY: build test
