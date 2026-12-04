#include "realfft.hpp"

#include <stdexcept>

namespace {

bool power_of_two(std::size_t n) { return n != 0 && (n & (n - 1)) == 0; }

}  // namespace

std::vector<Complex> rfft(const std::vector<double>& x) {
    if (!power_of_two(x.size())) throw std::invalid_argument("rfft: length must be a power of two");
    std::vector<Complex> full(x.begin(), x.end());
    fft(full, false);
    full.resize(x.size() / 2 + 1);
    return full;
}

std::vector<double> irfft(const std::vector<Complex>& X, std::size_t n) {
    if (!power_of_two(n)) throw std::invalid_argument("irfft: length must be a power of two");
    if (X.size() != n / 2 + 1) throw std::invalid_argument("irfft: wrong number of bins");
    std::vector<Complex> full(n);
    for (std::size_t k = 0; k <= n / 2; ++k) full[k] = X[k];
    full[0] = X[0].real();
    full[n / 2] = X[n / 2].real();
    // The upper half mirrors the lower half.
    for (std::size_t k = 1; k < n - k; ++k) {
        full[n - k] = std::conj(X[k]);
    }
    fft(full, true);
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i) x[i] = full[i].real();
    return x;
}

std::vector<double> power_spectrum(const std::vector<double>& x) {
    const std::vector<Complex> X = rfft(x);
    const std::size_t n = x.size();
    const double scale = 1.0 / (static_cast<double>(n) * static_cast<double>(n));
    std::vector<double> P(X.size());
    for (std::size_t k = 0; k < X.size(); ++k) {
        P[k] = std::norm(X[k]) * scale;
        // Bins k and n - k coincide for k == 0 and for k == n / 2.
        if (k != 0 && 2 * k != n) P[k] *= 2.0;
    }
    return P;
}

