#include "rowsoft.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {

bool is_open(const OpenFlags& open, std::size_t i) { return open.empty() || open[i] != 0; }

void check_batch(const LogitBatch& batch, double temperature, const OpenFlags& open) {
    if (batch.rows == 0 || batch.cols == 0 || batch.z.size() != batch.rows * batch.cols) {
        throw std::invalid_argument("bad batch shape");
    }
    if (!open.empty() && open.size() != batch.z.size()) throw std::invalid_argument("bad flag count");
    if (!(temperature > 0.0) || !std::isfinite(temperature)) throw std::invalid_argument("bad temperature");
    for (std::size_t r = 0; r < batch.rows; ++r) {
        bool any = false;
        for (std::size_t c = 0; c < batch.cols; ++c) any = any || is_open(open, r * batch.cols + c);
        if (!any) throw std::domain_error("row has no open entry");
    }
}

}  // namespace

std::vector<double> row_softmax(const LogitBatch& batch, double temperature, const OpenFlags& open) {
    check_batch(batch, temperature, open);
    const double ninf = -std::numeric_limits<double>::infinity();
    std::vector<double> p(batch.z.size(), 0.0);
    for (std::size_t r = 0; r < batch.rows; ++r) {
        const std::size_t base = r * batch.cols;
        double top = ninf;
        for (std::size_t c = 0; c < batch.cols; ++c) {
            if (is_open(open, base + c)) top = std::max(top, batch.z[base + c] / temperature);
        }
        double total = 0.0;
        for (std::size_t c = 0; c < batch.cols; ++c) {
            if (!is_open(open, base + c)) continue;
            p[base + c] = std::exp(batch.z[base + c] / temperature - top);
            total += p[base + c];
        }
        for (std::size_t c = 0; c < batch.cols; ++c) {
            p[base + c] = is_open(open, base + c) ? p[base + c] / total : 0.0;
        }
    }
    return p;
}

std::vector<double> row_log_softmax(const LogitBatch& batch, double temperature, const OpenFlags& open) {
    check_batch(batch, temperature, open);
    const double ninf = -std::numeric_limits<double>::infinity();
    std::vector<double> out(batch.z.size(), ninf);
    for (std::size_t r = 0; r < batch.rows; ++r) {
        const std::size_t base = r * batch.cols;
        double top = ninf;
        for (std::size_t c = 0; c < batch.cols; ++c) {
            if (is_open(open, base + c)) top = std::max(top, batch.z[base + c] / temperature);
        }
        double acc = 0.0;
        for (std::size_t c = 0; c < batch.cols; ++c) {
            if (is_open(open, base + c)) acc += std::exp(batch.z[base + c] / temperature - top);
        }
        const double lse = top + std::log(acc);
        for (std::size_t c = 0; c < batch.cols; ++c) {
            if (is_open(open, base + c)) out[base + c] = batch.z[base + c] / temperature - lse;
        }
    }
    return out;
}

double mean_cross_entropy(const LogitBatch& batch, const std::vector<std::size_t>& labels,
                          double temperature, const OpenFlags& open) {
    check_batch(batch, temperature, open);
    if (labels.size() != batch.rows) throw std::invalid_argument("need one label per row");
    const std::vector<double> logp = row_log_softmax(batch, temperature, open);
    double total = 0.0;
    for (std::size_t r = 0; r < batch.rows; ++r) {
        if (labels[r] >= batch.cols) throw std::out_of_range("label out of range");
        const std::size_t at = r * batch.cols + labels[r];
        if (!is_open(open, at)) throw std::domain_error("label names a closed entry");
        total -= logp[at];
    }
    return total / static_cast<double>(batch.rows);
}
