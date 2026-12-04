CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests -fsanitize=thread -pthread $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) ../src/reorder_buffer.cpp ../src/job_queue.cpp ../src/ordered_map.cpp test_hidden.cpp -o out/test_hidden
	setarch x86_64 -R ./out/test_hidden

.PHONY: test
