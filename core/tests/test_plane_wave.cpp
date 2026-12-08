// Plane wave in vacuum: phase velocity vs c and vs the Yee numerical-dispersion prediction.
//
// A current sheet (Jx, uniform in x and y) radiates plane waves along z. x and y are periodic,
// so the fields stay uniform in x and y; z ends in PML. The phase of Ex at two probes is
// measured by a single-frequency DFT over whole periods in steady state.

#include <cmath>
#include <complex>
#include <cstdio>

#include "fdtd.h"
#include "test_runner.h"

namespace {

constexpr double PI = 3.14159265358979323846;

TestResult plane_wave_speed() {
    const double wavelength = 20.0;  // cells
    const double courant = 0.5;
    const int period_steps = int(std::lround(wavelength / courant));  // 40 steps

    fdtd::Config cfg;
    cfg.cells[0] = 4;
    cfg.cells[1] = 4;
    cfg.cells[2] = 240;
    cfg.boundary[0] = fdtd::Boundary::Periodic;
    cfg.boundary[1] = fdtd::Boundary::Periodic;
    cfg.boundary[2] = fdtd::Boundary::Pml;
    cfg.pml_cells = 20;
    cfg.courant = courant;
    fdtd::Simulation sim(cfg);

    const double omega = 2.0 * PI / wavelength;
    const double dt = sim.dt();
    const double ramp = 3.0 * wavelength;
    const int k_sheet = sim.offset(2) + 20;
    const int k1 = k_sheet + 60, k2 = k_sheet + 160;
    const double distance = k2 - k1;

    auto& ex = sim.field(fdtd::Ex);
    const int start = 20 * period_steps, measure = 10 * period_steps;
    std::complex<double> a1 = 0.0, a2 = 0.0;
    for (int n = 0; n < start + measure; ++n) {
        sim.update_h();
        sim.update_e();
        const double t_half = (n + 0.5) * dt;
        const double r = t_half < ramp ? 0.5 * (1.0 - std::cos(PI * t_half / ramp)) : 1.0;
        const float j = float(dt * r * std::cos(omega * t_half));
        for (int i = 0; i < sim.nodes(0); ++i)
            for (int jj = 0; jj < sim.nodes(1); ++jj) ex[sim.index(i, jj, k_sheet)] -= j;
        sim.advance_time();
        if (n + 1 > start) {
            const std::complex<double> w = std::polar(1.0, -omega * sim.time());
            a1 += double(ex[sim.index(1, 1, k1)]) * w;
            a2 += double(ex[sim.index(1, 1, k2)]) * w;
        }
    }

    // Wave ~ cos(omega t - k z): the far probe lags by k * distance.
    const double k_exact = omega;
    double dphi = std::arg(a1) - std::arg(a2);
    dphi += 2.0 * PI * std::round((k_exact * distance - dphi) / (2.0 * PI));
    const double v = omega / (dphi / distance);

    // Yee dispersion along an axis: sin(omega dt / 2) / dt = sin(k dx / 2) / dx, with c = dx = 1.
    const double k_yee = 2.0 * std::asin(std::sin(omega * dt / 2.0) / dt);
    const double v_yee = omega / k_yee;

    const double err_c = std::abs(v - 1.0);
    const double err_yee = std::abs(v - v_yee) / v_yee;
    char buf[256];
    std::snprintf(buf, sizeof buf, "v = %.6f c, Yee prediction %.6f c; |v-c| = %.3f%% (< 1%%), |v-v_yee| = %.4f%% (< 0.1%%)",
                  v, v_yee, 100 * err_c, 100 * err_yee);
    return {err_c < 0.01 && err_yee < 0.001, buf};
}

REGISTER_TEST(plane_wave_speed);

}  // namespace
