CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=thread -pthread $(EXTRA)

build: build/test_parhist

build/test_parhist: src/parhist.cpp tests/test_parhist.cpp include/parhist.hpp include/parreduce.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/parhist.cpp tests/test_parhist.cpp -o $@

test: build
	setarch x86_64 -R ./build/test_parhist

.PHONY: build test
