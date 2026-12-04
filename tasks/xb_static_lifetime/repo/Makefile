CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/journal.hpp include/resource.hpp include/service.hpp include/app.hpp
SOURCES = src/app.cpp src/service.cpp src/resource.cpp src/journal_instance.cpp src/journal.cpp

build: build/test_life

build/test_life: tests/test_life.cpp $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_life.cpp $(SOURCES) -o $@

test: build
	./build/test_life

.PHONY: build test
