CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/rules.hpp include/graph.hpp include/planner.hpp include/runner.hpp
OBJS = build/rules.o build/graph.o build/planner.o build/runner.o

build: build/test_planner

build/%.o: src/%.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/test_planner: tests/test_planner.cpp $(OBJS) $(HEADERS)
	$(CXX) $(CXXFLAGS) tests/test_planner.cpp $(OBJS) -o $@

test: build
	./build/test_planner

.PHONY: build test
