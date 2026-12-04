CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)
SRC = src/hub.cpp src/signal.cpp src/connection.cpp

build: build/test_signal

build/test_signal: $(SRC) tests/test_signal.cpp include/hub.hpp include/signal.hpp include/connection.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_signal.cpp -o $@

test: build
	./build/test_signal

.PHONY: build test

