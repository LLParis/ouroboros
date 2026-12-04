CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) ../src/compensated.cpp ../src/running_stats.cpp ../src/covariance.cpp test_hidden.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test

