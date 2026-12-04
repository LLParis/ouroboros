CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/handle.hpp include/pool.hpp include/world.hpp include/census.hpp
OBJS = build/pool_instances.o build/world.o build/census.o

build: build/test_world

build/%.o: src/%.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/test_world: tests/test_world.cpp $(OBJS) $(HEADERS)
	$(CXX) $(CXXFLAGS) tests/test_world.cpp $(OBJS) -o $@

test: build
	./build/test_world

.PHONY: build test
