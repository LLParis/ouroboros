#pragma once

// The instantiations the library compiles once, in src/instances.cpp.
namespace linalg {

extern template class Vector<int>;
extern template class Vector<float>;
extern template class Vector<double>;

extern template class Matrix<int>;
extern template class Matrix<float>;
extern template class Matrix<double>;

extern template Vector<int> operator*(const Matrix<int>&, const Vector<int>&);
extern template Vector<float> operator*(const Matrix<float>&, const Vector<float>&);
extern template Vector<double> operator*(const Matrix<double>&, const Vector<double>&);

}  // namespace linalg
