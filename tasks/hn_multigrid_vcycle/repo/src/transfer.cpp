#include "transfer.hpp"

#include <stdexcept>

Vec restrict_full(const Vec& fine) {
    const std::size_t n = fine.size();
    if (!is_grid_size(n) || n < 3) throw std::invalid_argument("cannot restrict this grid");
    const std::size_t nc = (n - 1) / 2;
    Vec coarse(nc);
    for (std::size_t i = 0; i < nc; ++i) {
        coarse[i] = 0.25 * (fine[2 * i] + 2.0 * fine[2 * i] + fine[2 * i + 2]);
    }
    return coarse;
}

Vec prolong_linear(const Vec& coarse) {
    const std::size_t nc = coarse.size();
    if (!is_grid_size(nc)) throw std::invalid_argument("cannot prolong this grid");
    Vec fine(2 * nc + 1);
    for (std::size_t i = 0; i < nc; ++i) fine[2 * i + 1] = coarse[i];
    for (std::size_t i = 0; i <= nc; ++i) {
        const double left = i > 0 ? coarse[i - 1] : coarse[0];
        const double right = i < nc ? coarse[i] : coarse[nc - 1];
        fine[2 * i] = 0.5 * (left + right);
    }
    return fine;
}
