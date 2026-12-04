CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/codec.hpp include/text_codec.hpp include/geometry.hpp include/geometry_codec.hpp \
	      include/record.hpp include/settings.hpp
SOURCES = src/record.cpp src/settings.cpp

build: build/test_wire

build/test_wire: tests/test_wire.cpp $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_wire.cpp $(SOURCES) -o $@

test: build
	./build/test_wire

.PHONY: build test
