#pragma once
#include <cstddef>
#include <vector>

enum class Side { Left, Right, Bottom, Top };

// Explicit 5-point heat solver: u_new = u + alpha dt (u_xx + u_yy), with every
// neighbour read from the previous time level. The grid has nx columns and ny
// rows of any sizes, with spacings dx and dy. Left is x == 0, Right is
// x == nx - 1, Bottom is y == 0, Top is y == ny - 1.
//
// Sides are insulated unless fixed. Across an insulated side, the missing
// neighbour takes the value of the neighbour on the opposite side of the cell
// (a mirror), so with every side insulated the sum of u weighted by 1/2 per
// edge the cell lies on stays constant.
// The cells of a fixed side hold their value at all times and are never updated.
// Where fixed sides meet at a corner, Left and Right win over Bottom and Top.
class HeatGrid {
public:
    // Throws std::invalid_argument unless nx >= 2, ny >= 2, and dx, dy, alpha > 0.
    HeatGrid(std::size_t nx, std::size_t ny, double dx, double dy, double alpha);

    double& at(std::size_t x, std::size_t y) { return u_[y * nx_ + x]; }
    double at(std::size_t x, std::size_t y) const { return u_[y * nx_ + x]; }

    // Fixes a side at value from now on, writing its cells at once.
    void fix_side(Side side, double value);

    // Largest step for which the scheme stays stable on this grid's spacing.
    double stable_dt() const;

    // Advances one step and returns the largest absolute change of any cell in
    // that step. Throws std::invalid_argument unless 0 < dt <= stable_dt().
    double step(double dt);

    // Steps until a step's change is below tol or max_steps steps have run.
    // Returns the number of steps taken.
    int run_until(double dt, double tol, int max_steps);

private:
    std::size_t nx_, ny_;
    double dx_, dy_, alpha_;
    std::vector<double> u_, next_;
    std::vector<char> fixed_cell_;
    bool side_fixed_[4] = {false, false, false, false};
    double side_value_[4] = {0.0, 0.0, 0.0, 0.0};
};
