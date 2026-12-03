test:
	cmake -S . -B out -DCMAKE_CXX_FLAGS="$(EXTRA)"
	cmake --build out --target test_hidden
	./out/test_hidden

.PHONY: test
