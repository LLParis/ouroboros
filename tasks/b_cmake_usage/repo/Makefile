build:
	cmake -S . -B build -DCMAKE_CXX_FLAGS="$(EXTRA)"
	cmake --build build

test: build
	./build/test_engine

.PHONY: build test
