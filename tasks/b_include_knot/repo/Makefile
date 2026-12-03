CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/owner.hpp include/project.hpp include/task.hpp
SRCS = src/project.cpp src/task.cpp

build: build/test_project

build/test_project: tests/test_project.cpp tests/only_project.cpp $(SRCS) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_project.cpp tests/only_project.cpp $(SRCS) -o $@

test: build
	./build/test_project

.PHONY: build test
