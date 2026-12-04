#pragma once
#include <cstddef>
#include <initializer_list>
#include <stdexcept>
#include <vector>

// ---------------------------------------------------------------------------
// linalg: dense matrices and vectors over an element type T.
//
// Element types
//   E1  T is copyable, T{} is its zero, T{1} is its one, and T has the binary
//       operators +, - and *, and ==. Nothing else about T may be assumed:
//       no compound assignment, no ordering, no conversion from any other
//       type except T{1}, no functions from <cmath>.
//
// Instances
//   I1  The library provides Vector<T>, Matrix<T> and the product
//       Matrix<T> * Vector<T> for T = int, float and double, compiled once
//       in the library. A client that includes only linalg/matrix.hpp can use
//       every one of them for those three types.
//   I2  Such a client can also use m.cast<U>() on a Matrix<T> for every T and
//       every U among int, float and double, U == T included.
//   I3  A client gets Vector<T>, Matrix<T> and the product for an element
//       type T of its own (rule E1) by including linalg/matrix_impl.hpp in
//       one of its source files and explicitly instantiating those three
//       there. Every member then works for T, in that source file and in
//       the others that declare the same instantiations extern.
//
// Shapes and values
//   M1  Matrix(r, c) has r rows and c columns of zeros. Matrix(r, c, values)
//       takes the elements in row-major order and throws
//       std::invalid_argument unless it is given exactly r * c of them.
//   M2  at(r, c) throws std::out_of_range when r or c is outside the matrix.
//   M3  a + b throws std::invalid_argument unless a and b have the same shape.
//   M4  a * b is the matrix product, with a.rows() rows and b.cols()
//       columns. It throws std::invalid_argument when a.cols() != b.rows().
//   M5  Two matrices are equal when they have the same shape and equal
//       elements.
//   M6  transposed() has cols() rows and rows() columns; its element (c, r)
//       is the element (r, c) of the original.
//   M7  trace() is the sum of the diagonal elements. It throws
//       std::invalid_argument for a matrix that is not square.
//   M8  identity(n) is the n x n matrix with ones on the diagonal and zeros
//       elsewhere.
//   M9  m * v is the matrix-vector product, of size m.rows(). It throws
//       std::invalid_argument when m.cols() != v.size(). v.dot(w) and v + w
//       throw std::invalid_argument when the sizes differ.
//   M10 cast<U>() keeps the shape and converts every element with
//       static_cast<U>.
// ---------------------------------------------------------------------------

namespace linalg {

template <typename T>
class Vector {
public:
    Vector() = default;
    explicit Vector(std::size_t n);  // n zeros
    Vector(std::initializer_list<T> values);

    std::size_t size() const { return data_.size(); }
    T& operator[](std::size_t i) { return data_[i]; }
    const T& operator[](std::size_t i) const { return data_[i]; }

    T dot(const Vector& other) const;
    Vector operator+(const Vector& other) const;
    bool operator==(const Vector& other) const;

private:
    std::vector<T> data_;
};

template <typename T>
class Matrix {
public:
    Matrix() = default;
    Matrix(std::size_t rows, std::size_t cols);
    Matrix(std::size_t rows, std::size_t cols, std::initializer_list<T> values);
    static Matrix identity(std::size_t n);

    std::size_t rows() const { return rows_; }
    std::size_t cols() const { return cols_; }
    T& at(std::size_t r, std::size_t c);
    const T& at(std::size_t r, std::size_t c) const;

    Matrix operator+(const Matrix& other) const;
    Matrix operator*(const Matrix& other) const;
    Matrix transposed() const;
    T trace() const;
    bool operator==(const Matrix& other) const;

    template <typename U>
    Matrix<U> cast() const;

private:
    std::size_t rows_ = 0;
    std::size_t cols_ = 0;
    std::vector<T> data_;
};

template <typename T>
Vector<T> operator*(const Matrix<T>& m, const Vector<T>& v);

}  // namespace linalg

#include "linalg/instances.hpp"
