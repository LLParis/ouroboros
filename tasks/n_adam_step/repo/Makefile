CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_adam_opt

build/test_adam_opt: src/adam_opt.cpp tests/test_adam_opt.cpp include/adam_opt.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/adam_opt.cpp tests/test_adam_opt.cpp -o $@

test: build
	./build/test_adam_opt

.PHONY: build test
