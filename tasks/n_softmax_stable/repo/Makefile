CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_rowsoft

build/test_rowsoft: src/rowsoft.cpp tests/test_rowsoft.cpp include/rowsoft.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/rowsoft.cpp tests/test_rowsoft.cpp -o $@

test: build
	./build/test_rowsoft

.PHONY: build test
