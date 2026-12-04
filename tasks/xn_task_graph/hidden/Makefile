CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests -fsanitize=thread -pthread $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) ../src/task_graph.cpp ../src/ready_queue.cpp ../src/executor.cpp test_hidden.cpp -o out/test_hidden
	setarch x86_64 -R ./out/test_hidden

.PHONY: test

