CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/show.hpp include/show_builtin.hpp include/inventory.hpp include/table.hpp include/report.hpp
SOURCES = src/table.cpp src/report.cpp src/inventory.cpp src/show_builtin.cpp

build: build/test_show

build/test_show: tests/test_show.cpp $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_show.cpp $(SOURCES) -o $@

test: build
	./build/test_show

.PHONY: build test
