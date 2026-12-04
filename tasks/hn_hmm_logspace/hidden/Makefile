CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) ../src/logmath.cpp ../src/hmm_model.cpp ../src/hmm_forward.cpp ../src/hmm_viterbi.cpp test_hidden.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
