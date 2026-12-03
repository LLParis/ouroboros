CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -fopenmp -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) ../src/heat.cpp test_hidden.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
