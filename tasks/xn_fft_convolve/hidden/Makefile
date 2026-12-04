CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) ../src/fft.cpp ../src/realfft.cpp ../src/spectral.cpp ../src/convolve.cpp test_hidden.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test

