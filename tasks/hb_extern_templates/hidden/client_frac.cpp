#include "linalg/matrix_impl.hpp"

#include "client_frac.hpp"

template class linalg::Vector<Frac>;
template class linalg::Matrix<Frac>;
template linalg::Vector<Frac> linalg::operator*(const linalg::Matrix<Frac>&, const linalg::Vector<Frac>&);
