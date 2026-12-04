CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) ../src/tridiag.cpp ../src/locate.cpp ../src/spline.cpp test_hidden.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test

