CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/filter.hpp include/registry.hpp include/register.hpp include/pipeline.hpp
SOURCES = src/builtin_case.cpp src/builtin_text.cpp src/builtin_code.cpp src/pipeline.cpp src/registry.cpp

build: build/test_filters

build/test_filters: tests/test_filters.cpp $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_filters.cpp $(SOURCES) -o $@

test: build
	./build/test_filters

.PHONY: build test
