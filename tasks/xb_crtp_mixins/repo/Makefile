CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/mixins.hpp include/storage.hpp include/ring.hpp include/filter.hpp include/filters.hpp \
	      include/chain.hpp
SOURCES = src/chain.cpp src/filters.cpp

build: build/test_dsp

build/test_dsp: tests/test_dsp.cpp $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_dsp.cpp $(SOURCES) -o $@

test: build
	./build/test_dsp

.PHONY: build test
