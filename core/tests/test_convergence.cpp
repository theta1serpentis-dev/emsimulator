// Convergence: the TM110 mode of a closed PEC box. Its frequency error must fall by 3.5-4.5x
// when the cell size is halved (second-order scheme).
//
// The box is n x n cells in x and y (2 cells in z, Ez uniform in z). Ez starts as the exact
// mode shape sin(pi x / n) sin(pi y / n), H as zero; the mode then oscillates at the grid's
// frequency, measured from zero crossings of Ez at the centre over many periods.

#include <vector>

#include "fdtd.h"
#include "test_runner.h"
#include "test_util.h"

namespace {

// Relative frequency error vs the exact cavity frequency for an n x n cavity (cell = 1).
double cavity_frequency_error(int n, std::string& detail) {
    fdtd::Config cfg;
    cfg.cells[0] = n;
    cfg.cells[1] = n;
    cfg.cells[2] = 2;
    for (auto& b : cfg.boundary) b = fdtd::Boundary::Pec;
    fdtd::Simulation sim(cfg);

    auto& ez = sim.field(fdtd::Ez);
    const fdtd::Span I = sim.span(fdtd::Ez, 0), J = sim.span(fdtd::Ez, 1), K = sim.span(fdtd::Ez, 2);
    for (int i = I.lo; i < I.hi; ++i)
        for (int j = J.lo; j < J.hi; ++j)
            for (int k = K.lo; k < K.hi; ++k)
                ez[sim.index(i, j, k)] = float(std::sin(PI * i / n) * std::sin(PI * j / n));

    const double omega_exact = PI * std::sqrt(2.0) / n;
    const int periods = 40;
    const int steps = int(periods * 2.0 * PI / omega_exact / sim.dt()) + 2;
    const size_t probe = sim.index(n / 2, n / 2, 0);

    std::vector<double> crossings;
    double prev = ez[probe], prev_t = 0.0;
    for (int s = 0; s < steps; ++s) {
        sim.step();
        const double v = ez[probe], t = sim.time();
        if ((prev > 0.0) != (v > 0.0)) crossings.push_back(prev_t + (t - prev_t) * prev / (prev - v));
        prev = v;
        prev_t = t;
    }
    // Consecutive zero crossings are half a period apart.
    const double half_period = (crossings.back() - crossings.front()) / double(crossings.size() - 1);
    const double omega = PI / half_period;
    const double err = std::abs(omega - omega_exact) / omega_exact;
    detail += format("n=%d err=%.3e; ", n, err);
    return err;
}

TestResult convergence() {
    std::string detail;
    const double coarse = cavity_frequency_error(20, detail);
    const double fine = cavity_frequency_error(40, detail);
    const double ratio = coarse / fine;
    detail += format("ratio %.3f (3.5-4.5)", ratio);
    return {ratio >= 3.5 && ratio <= 4.5, detail};
}

REGISTER_TEST(convergence);

}  // namespace
