CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

SRCS = src/line_table.cpp src/sso_text.cpp
HDRS = include/line_table.hpp include/sso_text.hpp

build: build/test_sso_text

build/test_sso_text: $(SRCS) tests/test_sso_text.cpp $(HDRS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) tests/test_sso_text.cpp -o $@

test: build
	./build/test_sso_text

.PHONY: build test

