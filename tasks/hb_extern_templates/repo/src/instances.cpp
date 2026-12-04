#include "linalg/matrix_impl.hpp"

namespace linalg {

template <typename T>
Matrix<T> Matrix<T>::transposed() const {
    Matrix out(cols_, rows_);
    for (std::size_t r = 0; r < rows_; ++r) {
        for (std::size_t c = 0; c < cols_; ++c) out.at(c, r) = at(r, c);
    }
    return out;
}

template class Vector<int>;
template class Vector<long>;
template class Vector<double>;

template class Matrix<float>;
template class Matrix<double>;

template Vector<int> operator*(const Matrix<int>&, const Vector<int>&);
template Vector<double> operator*(const Matrix<double>&, const Vector<double>&);

template Matrix<double> Matrix<int>::cast<double>() const;
template Matrix<float> Matrix<double>::cast<float>() const;

}  // namespace linalg
