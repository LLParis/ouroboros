#include "lstm_cell.hpp"

#include <cmath>
#include <stdexcept>

namespace {

double sigmoid(double a) { return a >= 0.0 ? 1.0 / (1.0 + std::exp(-a)) : std::exp(a) / (1.0 + std::exp(a)); }

}  // namespace

void cell_forward(const LstmParams& p, const double* x, const std::vector<double>& h_prev,
                  const std::vector<double>& c_prev, std::vector<double>& h, std::vector<double>& c, CellCache& cache) {
    const std::size_t I = p.input, H = p.hidden;
    if (h_prev.size() != H || c_prev.size() != H) throw std::invalid_argument("lstm cell: state has the wrong size");
    std::vector<double> a(4 * H);
    for (std::size_t r = 0; r < 4 * H; ++r) {
        double sum = p.b[r];
        for (std::size_t k = 0; k < I; ++k) sum += p.w(r, k) * x[k];
        for (std::size_t k = 0; k < H; ++k) sum += p.w(r, I + k) * h_prev[k];
        a[r] = sum;
    }
    cache.x.assign(x, x + I);
    cache.h_prev = h_prev;
    cache.c_prev = c_prev;
    cache.i.resize(H);
    cache.f.resize(H);
    cache.g.resize(H);
    cache.o.resize(H);
    cache.c.resize(H);
    cache.tanh_c.resize(H);
    h.resize(H);
    c.resize(H);
    for (std::size_t k = 0; k < H; ++k) {
        cache.i[k] = sigmoid(a[k]);
        cache.f[k] = sigmoid(a[H + k]);
        cache.g[k] = std::tanh(a[2 * H + k]);
        cache.o[k] = sigmoid(a[3 * H + k]);
        cache.c[k] = cache.f[k] * c_prev[k] + cache.i[k] * cache.g[k];
        cache.tanh_c[k] = std::tanh(cache.c[k]);
        c[k] = cache.c[k];
        h[k] = cache.o[k] * cache.tanh_c[k];
    }
}

void cell_backward(LstmParams& p, const CellCache& cache, const std::vector<double>& dh, const std::vector<double>& dc,
                   std::vector<double>& dx, std::vector<double>& dh_prev, std::vector<double>& dc_prev) {
    const std::size_t I = p.input, H = p.hidden;
    if (dh.size() != H || dc.size() != H || cache.i.size() != H) throw std::invalid_argument("lstm cell: bad gradient size");
    std::vector<double> da(4 * H);
    dc_prev.assign(H, 0.0);
    for (std::size_t k = 0; k < H; ++k) {
        const double i = cache.i[k], f = cache.f[k], g = cache.g[k], o = cache.o[k], tc = cache.tanh_c[k];
        const double dc_total = dc[k] + dh[k] * o * (1.0 - tc * tc);
        dc_prev[k] = dc_total * f;
        da[k] = dc_total * g * i * (1.0 - i);
        da[H + k] = dc_total * cache.c_prev[k] * f * (1.0 - f);
        da[2 * H + k] = dc_total * i * (1.0 - g * g);
        da[3 * H + k] = dh[k] * tc * o * (1.0 - o);
    }
    dx.assign(I, 0.0);
    dh_prev.assign(H, 0.0);
    for (std::size_t r = 0; r < 4 * H; ++r) {
        p.db[r] += da[r];
        for (std::size_t k = 0; k < I; ++k) {
            p.dw(r, k) += da[r] * cache.x[k];
            dx[k] += da[r] * p.w(r, k);
        }
        for (std::size_t k = 0; k < H; ++k) {
            p.dw(r, I + k) += da[r] * cache.h_prev[k];
            dh_prev[k] += da[r] * p.w(r, I + k);
        }
    }
}
