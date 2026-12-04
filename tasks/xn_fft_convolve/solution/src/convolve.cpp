#include "convolve.hpp"

#include <algorithm>
#include <cmath>

#include "fft.hpp"

namespace {

// Product of the transforms of a and b, both zero-padded to `size`, brought
// back to the time domain.
std::vector<Complex> padded_product(const std::vector<double>& a, const std::vector<double>& b, std::size_t size) {
    std::vector<Complex> fa(size), fb(size);
    std::copy(a.begin(), a.end(), fa.begin());
    std::copy(b.begin(), b.end(), fb.begin());
    fft(fa, false);
    fft(fb, false);
    for (std::size_t i = 0; i < size; ++i) fa[i] *= fb[i];
    fft(fa, true);
    return fa;
}

}  // namespace

std::vector<double> convolve(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.empty() || b.empty()) return {};
    const std::size_t out = a.size() + b.size() - 1;
    const std::vector<Complex> product = padded_product(a, b, next_pow2(out));
    std::vector<double> c(out);
    for (std::size_t i = 0; i < out; ++i) c[i] = product[i].real();
    return c;
}

std::vector<double> correlate(const std::vector<double>& a, const std::vector<double>& b) {
    std::vector<double> reversed(b.rbegin(), b.rend());
    return convolve(a, reversed);
}

std::vector<double> autocorrelate(const std::vector<double>& x) {
    if (x.empty()) return {};
    const std::size_t n = x.size();
    // Room for every lag from -(n - 1) to n - 1, so that nothing wraps.
    const std::size_t size = next_pow2(2 * n - 1);
    std::vector<Complex> f(size);
    std::copy(x.begin(), x.end(), f.begin());
    fft(f, false);
    for (Complex& v : f) v = std::norm(v);
    fft(f, true);
    std::vector<double> r(n);
    for (std::size_t lag = 0; lag < n; ++lag) r[lag] = f[lag].real();
    return r;
}

std::vector<std::int64_t> convolve_exact(const std::vector<std::int64_t>& a, const std::vector<std::int64_t>& b) {
    const std::vector<double> da(a.begin(), a.end()), db(b.begin(), b.end());
    const std::vector<double> c = convolve(da, db);
    std::vector<std::int64_t> out(c.size());
    for (std::size_t i = 0; i < c.size(); ++i) out[i] = std::llround(c[i]);
    return out;
}
