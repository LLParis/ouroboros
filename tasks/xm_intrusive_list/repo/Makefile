CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_job_list

build/test_job_list: src/list_hook.cpp src/job_list.cpp tests/test_job_list.cpp include/list_hook.hpp include/job_list.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/list_hook.cpp src/job_list.cpp tests/test_job_list.cpp -o $@

test: build
	./build/test_job_list

.PHONY: build test

