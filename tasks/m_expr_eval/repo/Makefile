CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_expr

build/test_expr: src/expr.cpp tests/test_expr.cpp include/expr.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/expr.cpp tests/test_expr.cpp -o $@

test: build
	./build/test_expr

.PHONY: build test

