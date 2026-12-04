CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/logmath.cpp src/hmm_model.cpp src/hmm_forward.cpp src/hmm_viterbi.cpp
HDR = include/logmath.hpp include/hmm_model.hpp include/hmm_forward.hpp include/hmm_viterbi.hpp

build: build/test_hmm

build/test_hmm: $(SRC) $(HDR) tests/test_hmm.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_hmm.cpp -o $@

test: build
	./build/test_hmm

.PHONY: build test
