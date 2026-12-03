#pragma once
#include <cstddef>
#include <stdexcept>
#include <vector>

template <typename T>
class Stack {
public:
    void push(const T& value);
    T pop();
    std::size_t size() const;

private:
    std::vector<T> items_;
};
