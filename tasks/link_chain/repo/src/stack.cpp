#include "stack.hpp"

template <typename T>
void Stack<T>::push(const T& value) {
    items_.push_back(value);
}

template <typename T>
T Stack<T>::pop() {
    if (items_.empty()) {
        throw std::out_of_range("pop on empty stack");
    }
    T value = items_.back();
    items_.pop_back();
    return value;
}

template <typename T>
std::size_t Stack<T>::size() const {
    return items_.size();
}
