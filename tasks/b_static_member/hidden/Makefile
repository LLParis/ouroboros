CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp far_unit.cpp ../src/quota.cpp ../src/audit.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
