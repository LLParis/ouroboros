#include "fft.hpp"

#include <numbers>
#include <stdexcept>
#include <utility>

static bool power_of_two(std::size_t n) { return n != 0 && (n & (n - 1)) == 0; }

void fft(std::vector<cd>& a, bool inverse) {
    const std::size_t n = a.size();
    if (!power_of_two(n)) throw std::invalid_argument("length must be a power of two");
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    const double sign = inverse ? -1.0 : 1.0;
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const double step = sign * 2.0 * std::numbers::pi / double(len);
        for (std::size_t i = 0; i < n; i += len) {
            for (std::size_t k = 0; k < len / 2; ++k) {
                const cd u = a[i + k];
                const cd v = a[i + k + len / 2] * std::polar(1.0, step * double(k));
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
            }
        }
    }
    if (inverse) {
        for (cd& v : a) v /= double(n);
    }
}

std::vector<cd> rfft(const std::vector<double>& x) {
    const std::size_t n = x.size();
    if (n < 2 || !power_of_two(n)) throw std::invalid_argument("bad length");
    const std::size_t m = n / 2;
    std::vector<cd> z(m);
    for (std::size_t j = 0; j < m; ++j) z[j] = cd(x[2 * j], x[2 * j + 1]);
    fft(z, false);
    std::vector<cd> out(m + 1);
    for (std::size_t k = 0; k <= m; ++k) {
        const cd zk = z[k % m], zc = std::conj(z[(m - k) % m]);
        const cd even = 0.5 * (zk + zc);
        const cd odd = cd(0.0, 0.5) * (zk - zc);
        out[k] = even + std::polar(1.0, -2.0 * std::numbers::pi * double(k) / double(n)) * odd;
    }
    return out;
}

std::vector<double> irfft(const std::vector<cd>& spectrum, std::size_t n) {
    if (n < 2 || !power_of_two(n) || spectrum.size() != n / 2 + 1) throw std::invalid_argument("bad length");
    const std::size_t m = n / 2;
    std::vector<cd> z(m);
    for (std::size_t k = 0; k < m; ++k) {
        const cd xk = spectrum[k], xc = std::conj(spectrum[m - k]);
        const cd even = 0.5 * (xk + xc);
        const cd odd = 0.5 * (xk - xc) * std::polar(1.0, -2.0 * std::numbers::pi * double(k) / double(n));
        z[k] = even + cd(0.0, 1.0) * odd;
    }
    fft(z, true);
    std::vector<double> out(n);
    for (std::size_t j = 0; j < m; ++j) {
        out[2 * j] = z[j].real();
        out[2 * j + 1] = z[j].imag();
    }
    return out;
}

std::vector<double> convolve(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.empty() || b.empty()) return {};
    const std::size_t need = a.size() + a.size() - 1;
    std::size_t n = 2;
    while (n < need) n <<= 1;
    std::vector<double> pa(a), pb(b);
    pa.resize(n, 0.0);
    pb.resize(n, 0.0);
    std::vector<cd> fa = rfft(pa), fb = rfft(pb);
    for (std::size_t k = 0; k < fa.size(); ++k) fa[k] *= fb[k];
    std::vector<double> out = irfft(fa, n);
    out.resize(a.size() + b.size() - 1);
    return out;
}
