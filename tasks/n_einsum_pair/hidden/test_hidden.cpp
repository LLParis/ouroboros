#include <functional>
#include <map>
#include <random>
#include <stdexcept>

#include "einsum.hpp"
#include "mini_test.hpp"

using Shape = std::vector<std::size_t>;

static Tensor random_tensor(Shape shape, unsigned seed) {
    Tensor t(std::move(shape));
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> value(-1.0, 1.0);
    for (double& v : t.data) v = value(gen);
    return t;
}

static Tensor reference(const std::string& spec, const Tensor& a, const Tensor& b) {
    const std::size_t comma = spec.find(','), arrow = spec.find("->");
    const std::string la = spec.substr(0, comma), lb = spec.substr(comma + 1, arrow - comma - 1);
    const std::string lo = spec.substr(arrow + 2);
    std::map<char, std::size_t> dims, coord;
    for (std::size_t i = 0; i < la.size(); ++i) dims[la[i]] = a.shape[i];
    for (std::size_t i = 0; i < lb.size(); ++i) dims[lb[i]] = b.shape[i];
    Shape out_shape;
    for (char c : lo) out_shape.push_back(dims[c]);
    Tensor out(out_shape);
    std::vector<char> labels;
    for (auto& entry : dims) labels.push_back(entry.first);
    auto index = [&](const std::string& ls) {
        Shape idx;
        for (char c : ls) idx.push_back(coord[c]);
        return idx;
    };
    std::function<void(std::size_t)> visit = [&](std::size_t l) {
        if (l == labels.size()) {
            out.at(index(lo)) += a.at(index(la)) * b.at(index(lb));
            return;
        }
        for (std::size_t v = 0; v < dims[labels[l]]; ++v) {
            coord[labels[l]] = v;
            visit(l + 1);
        }
    };
    visit(0);
    return out;
}

struct Case {
    const char* spec;
    Shape a, b;
};

static void check_cases(const std::vector<Case>& cases) {
    unsigned seed = 1;
    for (const Case& c : cases) {
        Tensor a = random_tensor(c.a, seed++), b = random_tensor(c.b, seed++);
        Tensor r = einsum(c.spec, a, b), e = reference(c.spec, a, b);
        CHECK(r.shape == e.shape);
        CHECK_EQ(r.data.size(), e.data.size());
        for (std::size_t i = 0; i < e.data.size(); ++i) CHECK_NEAR(r.data[i], e.data[i], 1e-12);
    }
}

static bool rejects(const std::string& spec, const Tensor& a, const Tensor& b) {
    try {
        einsum(spec, a, b);
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

TEST(reordered_outputs) {
    check_cases({{"ijk,jl->lik", {2, 3, 4}, {3, 5}},
                 {"abc,cd->dba", {3, 2, 5}, {5, 4}},
                 {"ij,ij->ji", {3, 4}, {3, 4}},
                 {"i,j->ji", {3}, {5}},
                 {"ij,jk->kji", {2, 3}, {3, 4}}});
}

TEST(all_labels_summed_or_partly_summed) {
    check_cases({{"ij,k->k", {3, 4}, {5}}, {"ij,kl->li", {2, 3}, {4, 5}}, {"ijk,ijk->", {2, 3, 4}, {2, 3, 4}}});
}

TEST(repeated_labels_in_either_tensor) {
    check_cases({{"ii,->", {4, 4}, {}},
                 {"iij,jk->ki", {3, 3, 4}, {4, 2}},
                 {"ij,kk->ji", {2, 5}, {3, 3}},
                 {"aba,bc->ca", {3, 4, 3}, {4, 2}},
                 {"iii,i->i", {3, 3, 3}, {3}}});
}

TEST(rank_zero_inputs) {
    check_cases({{",ij->ji", {}, {2, 3}}, {"ijk,->kji", {2, 3, 4}, {}}, {",->", {}, {}}});
}

TEST(mismatch_across_tensors_throws) {
    CHECK(rejects("ij,jk->ik", random_tensor({2, 3}, 1), random_tensor({4, 2}, 2)));
    CHECK(rejects("j,ii->j", random_tensor({2}, 3), random_tensor({2, 3}, 4)));
}

TEST(mismatch_within_first_tensor_throws) {
    CHECK(rejects("ii,j->j", random_tensor({2, 3}, 5), random_tensor({2}, 6)));
    CHECK(rejects("ijj,->i", random_tensor({2, 4, 3}, 7), random_tensor({}, 8)));
}

TEST(malformed_specs_throw) {
    Tensor a = random_tensor({2, 2}, 9), b = random_tensor({2, 2}, 10);
    CHECK(rejects("ij,jk", a, b));
    CHECK(rejects("ij->ij", a, b));
    CHECK(rejects("ijk,jk->i", a, b));
    CHECK(rejects("ij,jk->iz", a, b));
    CHECK(rejects("ij,jk->ii", a, b));
}

TEST(zero_length_axes) {
    Tensor a({2, 0}), b({0, 3});
    Tensor r = einsum("ij,jk->ik", a, b);
    CHECK(r.shape == Shape({2, 3}));
    CHECK_EQ(r.data.size(), std::size_t(6));
    for (double v : r.data) CHECK_EQ(v, 0.0);
    Tensor s = einsum("ij,jk->ij", a, b);
    CHECK(s.shape == Shape({2, 0}));
    CHECK(s.data.empty());
    Tensor t = einsum("i,i->", Tensor({0}), Tensor({0}));
    CHECK_EQ(t.at({}), 0.0);
}

TEST_MAIN
