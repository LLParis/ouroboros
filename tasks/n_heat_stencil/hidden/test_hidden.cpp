#include <cmath>
#include <random>
#include <stdexcept>

#include "heat.hpp"
#include "mini_test.hpp"

static void compare_to_reference(std::size_t nx, std::size_t ny, double dx, double dy, Side a, double av,
                                 Side b, double bv, unsigned seed) {
    HeatGrid g(nx, ny, dx, dy, 0.7);
    std::mt19937 gen(seed);
    std::uniform_real_distribution<double> value(-1.0, 1.0);
    std::vector<double> u(nx * ny);
    for (std::size_t y = 0; y < ny; ++y)
        for (std::size_t x = 0; x < nx; ++x) g.at(x, y) = u[y * nx + x] = value(gen);
    g.fix_side(a, av);
    g.fix_side(b, bv);
    std::vector<char> fixed(nx * ny, 0);
    for (int pass = 0; pass < 2; ++pass) {
        for (Side s : {Side::Bottom, Side::Top, Side::Left, Side::Right}) {
            if (s != a && s != b) continue;
            double v = s == a ? av : bv;
            for (std::size_t y = 0; y < ny; ++y) {
                for (std::size_t x = 0; x < nx; ++x) {
                    bool on = (s == Side::Left && x == 0) || (s == Side::Right && x == nx - 1) ||
                              (s == Side::Bottom && y == 0) || (s == Side::Top && y == ny - 1);
                    if (on) {
                        u[y * nx + x] = v;
                        fixed[y * nx + x] = 1;
                    }
                }
            }
        }
    }
    const double dt = 0.9 / (2.0 * 0.7 * (1.0 / (dx * dx) + 1.0 / (dy * dy)));
    const double rx = 0.7 * dt / (dx * dx), ry = 0.7 * dt / (dy * dy);
    for (int s = 0; s < 41; ++s) {
        std::vector<double> v = u;
        for (std::size_t y = 0; y < ny; ++y) {
            for (std::size_t x = 0; x < nx; ++x) {
                std::size_t i = y * nx + x;
                if (fixed[i]) continue;
                double w = u[x > 0 ? i - 1 : i + 1], e = u[x + 1 < nx ? i + 1 : i - 1];
                double d = u[y > 0 ? i - nx : i + nx], t = u[y + 1 < ny ? i + nx : i - nx];
                v[i] = u[i] + rx * (w - 2 * u[i] + e) + ry * (d - 2 * u[i] + t);
            }
        }
        u = v;
        g.step(dt);
    }
    for (std::size_t y = 0; y < ny; ++y)
        for (std::size_t x = 0; x < nx; ++x) CHECK_NEAR(g.at(x, y), u[y * nx + x], 1e-11);
}

TEST(matches_reference_tall) { compare_to_reference(5, 13, 0.5, 1.5, Side::Left, 2.0, Side::Top, -1.0, 1); }

TEST(matches_reference_wide) { compare_to_reference(13, 5, 2.0, 0.75, Side::Right, 3.0, Side::Top, 1.0, 2); }

TEST(insulated_weighted_sum_constant) {
    const std::size_t nx = 7, ny = 11;
    HeatGrid g(nx, ny, 1.0, 0.5, 1.0);
    std::mt19937 gen(3);
    std::uniform_real_distribution<double> value(0.0, 1.0);
    for (std::size_t y = 0; y < ny; ++y)
        for (std::size_t x = 0; x < nx; ++x) g.at(x, y) = value(gen);
    auto total = [&] {
        double sum = 0.0;
        for (std::size_t y = 0; y < ny; ++y)
            for (std::size_t x = 0; x < nx; ++x)
                sum += g.at(x, y) * (x == 0 || x == nx - 1 ? 0.5 : 1.0) * (y == 0 || y == ny - 1 ? 0.5 : 1.0);
        return sum;
    };
    double before = total();
    for (int s = 0; s < 200; ++s) g.step(g.stable_dt());
    CHECK_NEAR(total(), before, 1e-9);
}

TEST(steady_profile_tall_grid) {
    HeatGrid g(3, 9, 2.0, 1.0, 1.0);
    g.fix_side(Side::Bottom, 0.0);
    g.fix_side(Side::Top, 1.0);
    g.run_until(g.stable_dt(), 1e-13, 40000);
    for (std::size_t y = 0; y < 9; ++y)
        for (std::size_t x = 0; x < 3; ++x) CHECK_NEAR(g.at(x, y), double(y) / 8.0, 1e-8);
}

TEST(corners_follow_left_and_right) {
    HeatGrid g(4, 3, 1.0, 1.0, 1.0);
    g.fix_side(Side::Left, 5.0);
    g.fix_side(Side::Bottom, 7.0);
    g.fix_side(Side::Top, 8.0);
    g.fix_side(Side::Right, 9.0);
    for (int s = 0; s < 3; ++s) g.step(0.1);
    CHECK_EQ(g.at(0, 0), 5.0);
    CHECK_EQ(g.at(0, 2), 5.0);
    CHECK_EQ(g.at(3, 0), 9.0);
    CHECK_EQ(g.at(3, 2), 9.0);
    CHECK_EQ(g.at(1, 0), 7.0);
    CHECK_EQ(g.at(2, 2), 8.0);
}

TEST(step_limit_on_uneven_spacing) {
    HeatGrid g(6, 4, 1.0, 3.0, 2.0);
    const double limit = 1.0 / (2.0 * 2.0 * (1.0 + 1.0 / 9.0));
    CHECK_NEAR(g.stable_dt(), limit, 1e-12);
    bool high = false, zero = false;
    g.step(limit);
    try {
        g.step(limit * 1.01);
    } catch (const std::invalid_argument&) {
        high = true;
    }
    try {
        g.step(0.0);
    } catch (const std::invalid_argument&) {
        zero = true;
    }
    CHECK(high);
    CHECK(zero);
}

TEST(constructor_rejects_bad_grid) {
    int threw = 0;
    for (auto [nx, ny, dx] : {std::tuple<std::size_t, std::size_t, double>{1, 4, 1.0}, {4, 1, 1.0}, {4, 4, 0.0}}) {
        try {
            HeatGrid g(nx, ny, dx, 1.0, 1.0);
        } catch (const std::invalid_argument&) {
            ++threw;
        }
    }
    CHECK_EQ(threw, 3);
}

TEST(run_until_counts_like_manual_steps) {
    auto make = [] {
        HeatGrid g(10, 6, 1.0, 1.0, 1.0);
        g.fix_side(Side::Right, 1.0);
        for (std::size_t y = 0; y < 6; ++y) g.at(2, y) = 1.0 + double(y);
        return g;
    };
    HeatGrid a = make(), b = make();
    const double dt = 0.2, tol = 1e-3;
    int steps = a.run_until(dt, tol, 5000);
    int manual = 0;
    double change = 1.0;
    std::vector<double> prev(60);
    while (change >= tol && manual < 5000) {
        for (std::size_t y = 0; y < 6; ++y)
            for (std::size_t x = 0; x < 10; ++x) prev[y * 10 + x] = b.at(x, y);
        b.step(dt);
        change = 0.0;
        for (std::size_t y = 0; y < 6; ++y)
            for (std::size_t x = 0; x < 10; ++x)
                change = std::fmax(change, std::fabs(b.at(x, y) - prev[y * 10 + x]));
        ++manual;
    }
    CHECK(manual < 5000);
    CHECK_EQ(steps, manual);
}

TEST_MAIN
