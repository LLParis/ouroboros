CC = gcc
CXX = g++
CFLAGS = -std=c11 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
AR = ar

build: build/test_all

build/libutil.a: src/cmath_util.c include/cmath_util.h
	mkdir -p build
	$(CC) $(CFLAGS) -c src/cmath_util.c -o build/cmath_util.o
	$(AR) rcs $@ build/cmath_util.o

build/libreport.a: src/report.cpp src/stack.cpp include/report.hpp include/stack.hpp include/cmath_util.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c src/report.cpp -o build/report.o
	$(CXX) $(CXXFLAGS) -c src/stack.cpp -o build/stack.o
	$(AR) rcs $@ build/report.o build/stack.o

build/test_all: tests/test_all.cpp tests/other_unit.cpp build/libutil.a build/libreport.a
	$(CXX) $(CXXFLAGS) tests/test_all.cpp tests/other_unit.cpp -Lbuild -lreport -lutil -o $@

test: build
	./build/test_all

.PHONY: build test
