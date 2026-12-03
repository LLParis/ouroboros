CXX = g++
CXXFLAGS = -std=c++20 -O0 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) -c ../src/grid.cpp -o out/grid.o
	ar rcs out/libgrid.a out/grid.o
	$(CXX) $(CXXFLAGS) test_hidden.cpp -Lout -lgrid -o out/test_hidden
	./out/test_hidden

.PHONY: test
