CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
SRCS = ../src/rules.cpp ../src/graph.cpp ../src/planner.cpp ../src/runner.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp second_user.cpp $(SRCS) -o out/test_hidden
	./out/test_hidden

.PHONY: test
