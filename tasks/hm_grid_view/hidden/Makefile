CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) ../src/grid.cpp ../src/grid_ops.cpp ../src/grid_view.cpp test_hidden.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test

