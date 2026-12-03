#pragma once
#include <cstddef>
#include <stdexcept>
#include <vector>

template <typename T>
class Stack {
public:
    void push(const T& value) { items_.push_back(value); }
    T pop() {
        if (items_.empty()) {
            throw std::out_of_range("pop on empty stack");
        }
        T value = items_.back();
        items_.pop_back();
        return value;
    }
    std::size_t size() const { return items_.size(); }

private:
    std::vector<T> items_;
};
