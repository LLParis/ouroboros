CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	clang++ -std=c++20 -I../include -I../tests $(EXTRA) -fsyntax-only test_hidden.cpp
	$(CXX) $(CXXFLAGS) test_hidden.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
