CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/lstm_params.cpp src/lstm_cell.cpp src/lstm_seq.cpp src/seq_loss.cpp
HDR = include/seq_tensor.hpp include/lstm_params.hpp include/lstm_cell.hpp include/lstm_seq.hpp include/seq_loss.hpp

build: build/test_lstm

build/test_lstm: $(SRC) $(HDR) tests/test_lstm.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_lstm.cpp -o $@

test: build
	./build/test_lstm

.PHONY: build test
