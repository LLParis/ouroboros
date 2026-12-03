CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp words_unit.cpp ../src/series.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
