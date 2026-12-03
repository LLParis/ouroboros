#pragma once
#include <vector>

using Vec = std::vector<double>;

// Layer normalization of one feature vector x of length n >= 1, with one gain
// and one bias per feature:
//   mu  = mean(x)
//   var = mean((x - mu)^2)          (divides by n)
//   s   = sqrt(var + eps)           (eps is added under the square root)
//   y_i = gain_i * (x_i - mu) / s + bias_i
Vec layer_norm(const Vec& x, const Vec& gain, const Vec& bias, double eps);

// RMS normalization. No mean is subtracted and there is no bias:
//   r   = sqrt(mean(x^2) + eps)     (eps is added to the mean square)
//   y_i = gain_i * x_i / r
Vec rms_norm(const Vec& x, const Vec& gain, double eps);

// Gradients of a scalar loss L with respect to the inputs of a forward pass,
// given dy_i = dL/dy_i. They are the exact derivatives of the formulas above,
// eps included.
struct NormGrads {
    Vec dx;     // dL/dx
    Vec dgain;  // dL/dgain
    Vec dbias;  // dL/dbias; left empty by rms_norm_backward
};

// Backward pass of layer_norm. With xhat_i = (x_i - mu) / s and
// g_i = dy_i * gain_i:
//   dbias_i = dy_i
//   dgain_i = dy_i * xhat_i
//   dx_i    = (g_i - mean(g) - xhat_i * mean(g * xhat)) / s
// Every feature has its own gain, so the gains stay inside both means.
NormGrads layer_norm_backward(const Vec& x, const Vec& gain, double eps, const Vec& dy);

// Backward pass of rms_norm. With g_i = dy_i * gain_i:
//   dgain_i = dy_i * x_i / r
//   dx_i    = g_i / r - x_i * mean(g * x) / r^3
NormGrads rms_norm_backward(const Vec& x, const Vec& gain, double eps, const Vec& dy);

// Errors, for all four functions:
//   std::invalid_argument  x is empty, another vector does not have the length
//                          of x, or eps is negative or not finite
//   std::domain_error      the value under the square root is exactly zero,
//                          which needs eps == 0 and a constant x (layer norm)
//                          or an all-zero x (RMS norm)
