CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_csv

build/test_csv: src/csv_record.cpp tests/test_csv.cpp include/csv_record.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/csv_record.cpp tests/test_csv.cpp -o $@

test: build
	./build/test_csv

.PHONY: build test

