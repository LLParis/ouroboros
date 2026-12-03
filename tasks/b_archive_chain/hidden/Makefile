CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../tests $(EXTRA)

test:
	$(MAKE) -C .. build
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
