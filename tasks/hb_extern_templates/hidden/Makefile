CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
# Rule I1: the int, float and double instances are compiled once, in the library. The test file includes only
# linalg/matrix.hpp, so its object must take those members from the library and compile none of them itself.
LIBSYMS = linalg::(Matrix|Vector)<(int|float|double)>::|linalg::operator\*<(int|float|double)>

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) -c test_hidden.cpp -o out/test_hidden.o
	@nm -C out/test_hidden.o > out/test_hidden.syms
	@if grep -E ' [WTt] ($(LIBSYMS))' out/test_hidden.syms; then echo "rule I1 broken: the client compiled library instances"; exit 1; fi
	@for s in 'linalg::Matrix<double>::trace() const' 'linalg::Matrix<int>::transposed() const' 'linalg::Vector<float>::dot('; do grep -qF " U $$s" out/test_hidden.syms || { echo "rule I1 broken: $$s is not taken from the library"; exit 1; }; done
	$(CXX) $(CXXFLAGS) out/test_hidden.o client_frac.cpp ../src/instances.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
