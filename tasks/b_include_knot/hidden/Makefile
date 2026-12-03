CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
UNITS = only_owner.cpp only_project.cpp only_task.cpp task_first.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp $(UNITS) ../src/project.cpp ../src/task.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
