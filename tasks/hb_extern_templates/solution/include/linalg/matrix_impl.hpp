#pragma once
#include <stdexcept>

#include "linalg/matrix.hpp"

// Definitions of the templates declared in linalg/matrix.hpp.
namespace linalg {

template <typename T>
Vector<T>::Vector(std::size_t n) : data_(n, T{}) {}

template <typename T>
Vector<T>::Vector(std::initializer_list<T> values) : data_(values) {}

template <typename T>
T Vector<T>::dot(const Vector& other) const {
    if (size() != other.size()) throw std::invalid_argument("vector sizes differ");
    T sum{};
    for (std::size_t i = 0; i < size(); ++i) sum = sum + data_[i] * other.data_[i];
    return sum;
}

template <typename T>
Vector<T> Vector<T>::operator+(const Vector& other) const {
    if (size() != other.size()) throw std::invalid_argument("vector sizes differ");
    Vector out(size());
    for (std::size_t i = 0; i < size(); ++i) out.data_[i] = data_[i] + other.data_[i];
    return out;
}

template <typename T>
bool Vector<T>::operator==(const Vector& other) const {
    return data_ == other.data_;
}

template <typename T>
Matrix<T>::Matrix(std::size_t rows, std::size_t cols) : rows_(rows), cols_(cols), data_(rows * cols, T{}) {}

template <typename T>
Matrix<T>::Matrix(std::size_t rows, std::size_t cols, std::initializer_list<T> values)
    : rows_(rows), cols_(cols), data_(values) {
    if (data_.size() != rows * cols) throw std::invalid_argument("wrong number of values");
}

template <typename T>
Matrix<T> Matrix<T>::identity(std::size_t n) {
    Matrix out(n, n);
    for (std::size_t i = 0; i < n; ++i) out.at(i, i) = T{1};
    return out;
}

template <typename T>
T& Matrix<T>::at(std::size_t r, std::size_t c) {
    if (r >= rows_ || c >= cols_) throw std::out_of_range("no such element");
    return data_[r * cols_ + c];
}

template <typename T>
const T& Matrix<T>::at(std::size_t r, std::size_t c) const {
    if (r >= rows_ || c >= cols_) throw std::out_of_range("no such element");
    return data_[r * cols_ + c];
}

template <typename T>
Matrix<T> Matrix<T>::operator+(const Matrix& other) const {
    if (rows_ != other.rows_ || cols_ != other.cols_) throw std::invalid_argument("shapes differ");
    Matrix out(rows_, cols_);
    for (std::size_t i = 0; i < data_.size(); ++i) out.data_[i] = data_[i] + other.data_[i];
    return out;
}

template <typename T>
Matrix<T> Matrix<T>::operator*(const Matrix& other) const {
    if (cols_ != other.rows_) throw std::invalid_argument("shapes do not fit");
    Matrix out(rows_, other.cols_);
    for (std::size_t r = 0; r < rows_; ++r) {
        for (std::size_t c = 0; c < other.cols_; ++c) {
            T sum{};
            for (std::size_t k = 0; k < cols_; ++k) sum = sum + at(r, k) * other.at(k, c);
            out.at(r, c) = sum;
        }
    }
    return out;
}

template <typename T>
Matrix<T> Matrix<T>::transposed() const {
    Matrix out(cols_, rows_);
    for (std::size_t r = 0; r < rows_; ++r) {
        for (std::size_t c = 0; c < cols_; ++c) out.at(c, r) = at(r, c);
    }
    return out;
}

template <typename T>
T Matrix<T>::trace() const {
    if (rows_ != cols_) throw std::invalid_argument("not square");
    T total{};
    for (std::size_t i = 0; i < rows_; ++i) total = total + at(i, i);
    return total;
}

template <typename T>
bool Matrix<T>::operator==(const Matrix& other) const {
    return rows_ == other.rows_ && cols_ == other.cols_ && data_ == other.data_;
}

template <typename T>
template <typename U>
Matrix<U> Matrix<T>::cast() const {
    Matrix<U> out(rows_, cols_);
    for (std::size_t r = 0; r < rows_; ++r) {
        for (std::size_t c = 0; c < cols_; ++c) out.at(r, c) = static_cast<U>(at(r, c));
    }
    return out;
}

template <typename T>
Vector<T> operator*(const Matrix<T>& m, const Vector<T>& v) {
    if (m.cols() != v.size()) throw std::invalid_argument("sizes do not fit");
    Vector<T> out(m.rows());
    for (std::size_t r = 0; r < m.rows(); ++r) {
        T sum{};
        for (std::size_t c = 0; c < m.cols(); ++c) sum = sum + m.at(r, c) * v[c];
        out[r] = sum;
    }
    return out;
}

}  // namespace linalg
