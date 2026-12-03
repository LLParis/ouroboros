#include "einsum.hpp"

#include <algorithm>
#include <stdexcept>

static std::vector<std::size_t> strides_of(const std::vector<std::size_t>& shape) {
    std::vector<std::size_t> strides(shape.size(), 1);
    for (std::size_t i = shape.size(); i-- > 1;) strides[i - 1] = strides[i] * shape[i];
    return strides;
}

Tensor einsum(const std::string& spec, const Tensor& a, const Tensor& b) {
    const std::size_t comma = spec.find(','), arrow = spec.find("->");
    if (comma == std::string::npos || arrow == std::string::npos || comma > arrow) {
        throw std::invalid_argument("bad spec");
    }
    const std::string la = spec.substr(0, comma), lb = spec.substr(comma + 1, arrow - comma - 1);
    const std::string lo = spec.substr(arrow + 2);
    if (la.size() != a.shape.size() || lb.size() != b.shape.size()) throw std::invalid_argument("bad rank");

    std::string labels;
    std::vector<std::size_t> dims;
    for (std::size_t i = 0; i < la.size(); ++i) {
        const std::size_t pos = labels.find(la[i]);
        if (pos == std::string::npos) {
            labels += la[i];
            dims.push_back(a.shape[i]);
        } else if (dims[pos] != a.shape[i]) {
            throw std::invalid_argument("axis length mismatch");
        }
    }
    for (std::size_t i = 0; i < lb.size(); ++i) {
        const std::size_t pos = labels.find(lb[i]);
        if (pos == std::string::npos) {
            labels += lb[i];
            dims.push_back(b.shape[i]);
        } else if (dims[pos] != b.shape[i]) {
            throw std::invalid_argument("axis length mismatch");
        }
    }
    std::vector<std::size_t> out_shape;
    for (char c : lo) {
        const std::size_t pos = labels.find(c);
        if (pos == std::string::npos || std::count(lo.begin(), lo.end(), c) > 1) {
            throw std::invalid_argument("bad output label");
        }
        out_shape.push_back(dims[pos]);
    }

    const std::size_t n = labels.size();
    std::vector<std::size_t> step_a(n, 0), step_b(n, 0), step_o(n, 0);
    const std::vector<std::size_t> sa = strides_of(a.shape), sb = strides_of(b.shape);
    const std::vector<std::size_t> so = strides_of(out_shape);
    for (std::size_t i = 0; i < la.size(); ++i) step_a[labels.find(la[i])] += sa[i];
    for (std::size_t i = 0; i < lb.size(); ++i) step_b[labels.find(lb[i])] += sb[i];
    for (std::size_t i = 0; i < lo.size(); ++i) step_o[labels.find(lo[i])] = so[i];

    Tensor out(out_shape);
    if (std::find(dims.begin(), dims.end(), std::size_t(0)) != dims.end()) return out;
    std::vector<std::size_t> coord(n, 0);
    std::size_t ia = 0, ib = 0, io = 0;
    while (true) {
        out.data[io] += a.data[ia] * b.data[ib];
        std::size_t l = n;
        while (l-- > 0) {
            ++coord[l];
            ia += step_a[l];
            ib += step_b[l];
            io += step_o[l];
            if (coord[l] < dims[l]) break;
            coord[l] = 0;
            ia -= dims[l] * step_a[l];
            ib -= dims[l] * step_b[l];
            io -= dims[l] * step_o[l];
            if (l == 0) return out;
        }
        if (n == 0) return out;
    }
}
