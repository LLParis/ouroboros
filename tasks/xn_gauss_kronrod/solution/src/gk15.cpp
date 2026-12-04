#include "gk15.hpp"

#include <cmath>
#include <stdexcept>

namespace {

// Nodes of the 15-point Kronrod rule on [-1, 1] (positive half, descending).
const double xgk[8] = {
    0.991455371120812639206854697526329, 0.949107912342758524526189684047851,
    0.864864423359769072789712788640926, 0.741531185599394439863864773280788,
    0.586087235467691130294144845693013, 0.405845151377397166906606412076961,
    0.207784955007898467600689403773245, 0.000000000000000000000000000000000,
};

// Weights of the 15-point Kronrod rule, matching xgk.
const double wgk[8] = {
    0.022935322010529224963732008058970, 0.063092092629978553290700663189204,
    0.104790010322250183839876322541518, 0.140653259715525918745189590510238,
    0.169004726639267902826583426598550, 0.190350578064785409913256402421014,
    0.204432940075298892414161999234649, 0.209482141084727828012999174891714,
};

// Weights of the 7-point Gauss rule for its nodes xgk[1], xgk[3], xgk[5], xgk[7].
const double wg[4] = {
    0.129484966168869693270611432679082, 0.279705391489276667901467771423780,
    0.381830050505118944950369775488975, 0.417959183673469387755102040816327,
};

}  // namespace

RuleResult gk15(const std::function<double(double)>& f, double a, double b) {
    if (!std::isfinite(a) || !std::isfinite(b)) throw std::invalid_argument("gk15: limits must be finite");
    RuleResult r;
    if (a == b) return r;
    const double center = 0.5 * (a + b);
    const double half = 0.5 * (b - a);
    const double fc = f(center);
    double resk = fc * wgk[7];
    double resg = fc * wg[3];
    for (int j = 0; j < 3; ++j) {
        const int k = 2 * j + 1;
        const double dx = half * xgk[k];
        const double f1 = f(center - dx), f2 = f(center + dx);
        resg += wg[j] * (f1 + f2);
        resk += wgk[k] * (f1 + f2);
    }
    for (int j = 0; j < 4; ++j) {
        const int k = 2 * j;
        const double dx = half * xgk[k];
        const double f1 = f(center - dx), f2 = f(center + dx);
        resk += wgk[k] * (f1 + f2);
    }
    r.value = resk * half;
    r.gauss = resg * half;
    r.error = std::fabs(r.value - r.gauss);
    return r;
}

