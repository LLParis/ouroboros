CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp client_pools.cpp ../src/pool_instances.cpp ../src/world.cpp ../src/census.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
