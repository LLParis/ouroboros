CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)
SRC = src/json_lexer.cpp src/json_parser.cpp src/json_writer.cpp
HDR = include/json_value.hpp include/json_lexer.hpp include/json_parser.hpp include/json_writer.hpp

build: build/test_json

build/test_json: $(SRC) $(HDR) tests/test_json.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_json.cpp -o $@

test: build
	./build/test_json

.PHONY: build test

