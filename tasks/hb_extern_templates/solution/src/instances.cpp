#include "linalg/matrix_impl.hpp"

namespace linalg {

template class Vector<int>;
template class Vector<float>;
template class Vector<double>;

template class Matrix<int>;
template class Matrix<float>;
template class Matrix<double>;

template Vector<int> operator*(const Matrix<int>&, const Vector<int>&);
template Vector<float> operator*(const Matrix<float>&, const Vector<float>&);
template Vector<double> operator*(const Matrix<double>&, const Vector<double>&);

template Matrix<int> Matrix<int>::cast<int>() const;
template Matrix<float> Matrix<int>::cast<float>() const;
template Matrix<double> Matrix<int>::cast<double>() const;
template Matrix<int> Matrix<float>::cast<int>() const;
template Matrix<float> Matrix<float>::cast<float>() const;
template Matrix<double> Matrix<float>::cast<double>() const;
template Matrix<int> Matrix<double>::cast<int>() const;
template Matrix<float> Matrix<double>::cast<float>() const;
template Matrix<double> Matrix<double>::cast<double>() const;

}  // namespace linalg
