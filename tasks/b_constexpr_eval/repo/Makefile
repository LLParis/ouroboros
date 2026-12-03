CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_ctkit build/clang_ok

build/test_ctkit: tests/test_ctkit.cpp include/ctkit.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_ctkit.cpp -o $@

build/clang_ok: tests/test_ctkit.cpp include/ctkit.hpp
	mkdir -p build
	clang++ -std=c++20 -Iinclude $(EXTRA) -fsyntax-only tests/test_ctkit.cpp
	touch $@

test: build
	./build/test_ctkit

.PHONY: build test
