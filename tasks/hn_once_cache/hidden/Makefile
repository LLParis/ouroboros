CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests -fsanitize=thread -pthread $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) ../src/lru_index.cpp ../src/flight.cpp ../src/once_cache.cpp test_hidden.cpp -o out/test_hidden
	setarch x86_64 -R ./out/test_hidden

.PHONY: test
