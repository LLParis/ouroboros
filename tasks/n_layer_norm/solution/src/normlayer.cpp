#include "normlayer.hpp"

#include <cmath>
#include <initializer_list>
#include <stdexcept>

namespace {

void check_inputs(const Vec& x, std::initializer_list<const Vec*> others, double eps) {
    if (x.empty()) throw std::invalid_argument("x is empty");
    for (const Vec* v : others) {
        if (v->size() != x.size()) throw std::invalid_argument("length mismatch");
    }
    if (!(eps >= 0.0) || !std::isfinite(eps)) throw std::invalid_argument("bad eps");
}

double mean_of(const Vec& v) {
    double sum = 0.0;
    for (double e : v) sum += e;
    return sum / static_cast<double>(v.size());
}

double variance_of(const Vec& v, double mu) {
    double sum = 0.0;
    for (double e : v) sum += (e - mu) * (e - mu);
    return sum / static_cast<double>(v.size());
}

}  // namespace

Vec layer_norm(const Vec& x, const Vec& gain, const Vec& bias, double eps) {
    check_inputs(x, {&gain, &bias}, eps);
    const double mu = mean_of(x);
    const double s = std::sqrt(variance_of(x, mu) + eps);
    if (s == 0.0) throw std::domain_error("constant input needs eps > 0");
    Vec y(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) y[i] = gain[i] * (x[i] - mu) / s + bias[i];
    return y;
}

Vec rms_norm(const Vec& x, const Vec& gain, double eps) {
    check_inputs(x, {&gain}, eps);
    double sq = 0.0;
    for (double e : x) sq += e * e;
    const double r = std::sqrt(sq / static_cast<double>(x.size()) + eps);
    if (r == 0.0) throw std::domain_error("zero input needs eps > 0");
    Vec y(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) y[i] = gain[i] * x[i] / r;
    return y;
}

NormGrads layer_norm_backward(const Vec& x, const Vec& gain, double eps, const Vec& dy) {
    check_inputs(x, {&gain, &dy}, eps);
    const std::size_t n = x.size();
    const double mu = mean_of(x);
    const double s = std::sqrt(variance_of(x, mu) + eps);
    if (s == 0.0) throw std::domain_error("constant input needs eps > 0");
    Vec xhat(n);
    double mean_g = 0.0, mean_g_xhat = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        xhat[i] = (x[i] - mu) / s;
        mean_g += dy[i] * gain[i];
        mean_g_xhat += dy[i] * gain[i] * xhat[i];
    }
    mean_g /= static_cast<double>(n);
    mean_g_xhat /= static_cast<double>(n);
    NormGrads out;
    out.dbias = dy;
    out.dgain.resize(n);
    out.dx.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        out.dgain[i] = dy[i] * xhat[i];
        out.dx[i] = (dy[i] * gain[i] - mean_g - xhat[i] * mean_g_xhat) / s;
    }
    return out;
}

NormGrads rms_norm_backward(const Vec& x, const Vec& gain, double eps, const Vec& dy) {
    check_inputs(x, {&gain, &dy}, eps);
    const std::size_t n = x.size();
    double ms = 0.0;
    for (double e : x) ms += e * e;
    ms /= static_cast<double>(n);
    const double r = std::sqrt(ms + eps);
    if (r == 0.0) throw std::domain_error("zero input needs eps > 0");
    double mean_gx = 0.0;
    for (std::size_t i = 0; i < n; ++i) mean_gx += dy[i] * gain[i] * x[i];
    mean_gx /= static_cast<double>(n);
    NormGrads out;
    out.dgain.resize(n);
    out.dx.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        out.dgain[i] = dy[i] * x[i] / r;
        out.dx[i] = dy[i] * gain[i] / r - x[i] * mean_gx / (r * r * r);
    }
    return out;
}
