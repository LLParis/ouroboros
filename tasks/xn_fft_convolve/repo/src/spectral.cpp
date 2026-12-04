#include "spectral.hpp"

#include <cmath>
#include <stdexcept>

std::vector<double> fft_frequencies(std::size_t n, double sample_rate) {
    std::vector<double> f(n);
    const double step = n == 0 ? 0.0 : sample_rate / static_cast<double>(n);
    for (std::size_t k = 0; k < n; ++k) {
        // Bins up to (n - 1) / 2 are non-negative, the rest wrap to negative.
        const double index = k <= (n - 1) / 2 ? static_cast<double>(k) : static_cast<double>(k) - static_cast<double>(n);
        f[k] = index * step;
    }
    return f;
}

std::vector<double> rfft_frequencies(std::size_t n, double sample_rate) {
    if (n == 0) throw std::invalid_argument("rfft_frequencies: empty transform");
    std::vector<double> f(n / 2 + 1);
    for (std::size_t k = 0; k < f.size(); ++k) f[k] = static_cast<double>(k) * sample_rate / static_cast<double>(n);
    return f;
}

std::vector<double> fftshift(const std::vector<double>& bins) {
    const std::size_t n = bins.size();
    std::vector<double> out(n);
    // The first negative frequency sits at bin (n + 1) / 2.
    for (std::size_t i = 0; i < n; ++i) out[i] = bins[(i + (n + 1) / 2) % n];
    return out;
}

std::vector<double> ifftshift(const std::vector<double>& bins) {
    const std::size_t n = bins.size();
    std::vector<double> out(n);
    for (std::size_t i = 0; i < n; ++i) out[i] = bins[(i + (n + 1) / 2) % n];
    return out;
}

std::vector<double> hann_window(std::size_t n, bool periodic) {
    std::vector<double> w(n, 1.0);
    if (n < 2) return w;
    const double pi = std::acos(-1.0);
    const double denom = static_cast<double>(periodic ? n : n - 1);
    for (std::size_t i = 0; i < n; ++i) w[i] = 0.5 - 0.5 * std::cos(2.0 * pi * static_cast<double>(i) / denom);
    return w;
}

