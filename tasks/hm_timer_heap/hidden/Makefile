CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) ../src/slot_table.cpp ../src/timer_queue.cpp test_hidden.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test

