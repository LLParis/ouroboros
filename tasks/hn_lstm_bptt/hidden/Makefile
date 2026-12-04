CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) ../src/lstm_params.cpp ../src/lstm_cell.cpp ../src/lstm_seq.cpp ../src/seq_loss.cpp test_hidden.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
