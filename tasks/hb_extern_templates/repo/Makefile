CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/linalg/matrix.hpp include/linalg/instances.hpp include/linalg/matrix_impl.hpp
OBJS = build/instances.o

build: build/test_linalg

build/%.o: src/%.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/test_linalg: tests/test_linalg.cpp $(OBJS) $(HEADERS)
	$(CXX) $(CXXFLAGS) tests/test_linalg.cpp $(OBJS) -o $@

test: build
	./build/test_linalg

.PHONY: build test
