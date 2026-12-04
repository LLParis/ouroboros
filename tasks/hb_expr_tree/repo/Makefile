CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/expr.hpp include/parse.hpp include/ops.hpp include/builder.hpp
SRCS = src/expr.cpp src/parse.cpp src/ops.cpp src/builder.cpp

build: build/test_expr

build/test_expr: tests/test_expr.cpp $(SRCS) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_expr.cpp $(SRCS) -o $@

test: build
	./build/test_expr

.PHONY: build test
