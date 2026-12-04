CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/ser/concepts.hpp include/ser/serialize.hpp include/ser/text.hpp include/shop.hpp
SOURCES = src/text.cpp src/shop.cpp

build: build/test_serializer

build/test_serializer: tests/test_serializer.cpp $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_serializer.cpp $(SOURCES) -o $@

test: build
	./build/test_serializer

.PHONY: build test
