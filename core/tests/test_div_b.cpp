// div B = 0: the Yee update keeps the discrete divergence of B at its initial value (zero).
// Run the dipole for 10,000 steps and check max |div B| in the interior (the PML uses
// stretched coordinates, so the ordinary divergence there is not expected to vanish).
//
// Threshold 1e-4 x field scale: float32 rounding accumulates to ~1e-5 over 10,000 steps
// (a double build of the same code gives ~5e-15). A real bug shows up near 1e-1.

#include <algorithm>

#include "fdtd.h"
#include "test_runner.h"
#include "test_util.h"

namespace {

TestResult div_b() {
    fdtd::Config cfg;
    for (int& c : cfg.cells) c = 30;
    cfg.pml_cells = 10;
    fdtd::Simulation sim(cfg);
    auto& d = sim.dipole();
    d.enabled = true;
    for (int a = 0; a < 3; ++a) d.node[a] = sim.offset(a) + 15;
    d.omega = 2.0 * PI / 20.0;
    d.ramp_time = 40.0;

    for (int s = 0; s < 10000; ++s) sim.step();

    const auto& hx = sim.field(fdtd::Hx);
    const auto& hy = sim.field(fdtd::Hy);
    const auto& hz = sim.field(fdtd::Hz);
    double max_div = 0.0, scale = 0.0;
    const int lo = sim.offset(0), hi = sim.offset(0) + 30;  // cubic interior
    for (int i = lo; i < hi; ++i)
        for (int j = lo; j < hi; ++j)
            for (int k = lo; k < hi; ++k) {
                const size_t id = sim.index(i, j, k);
                // Divergence at the cell centre (i+1/2, j+1/2, k+1/2).
                const double div = (double(hx[sim.index(i + 1, j, k)]) - hx[id]) +
                                   (double(hy[sim.index(i, j + 1, k)]) - hy[id]) + (double(hz[id + 1]) - hz[id]);
                max_div = std::max(max_div, std::abs(div));
                scale = std::max({scale, double(std::abs(hx[id])), double(std::abs(hy[id])), double(std::abs(hz[id]))});
            }
    const double rel = max_div / scale;
    return {rel < 1e-4, format("max|div B| = %.3e, field scale %.3e, ratio %.2e (< 1e-4) after 10000 steps", max_div,
                               scale, rel)};
}

REGISTER_TEST(div_b);

}  // namespace
