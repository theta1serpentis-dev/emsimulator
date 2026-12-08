// PML reflection: a broadband dipole pulse in a small box (40^3 interior + PML) is compared
// with the same pulse in a large reference box whose walls are too far for any reflection to
// come back in time. The difference at probes near the PML (normal, oblique and corner
// incidence) is the reflected wave; it must stay below 1 % of the incident peak.

#include <algorithm>
#include <memory>

#include "fdtd.h"
#include "test_runner.h"
#include "test_util.h"

namespace {

struct Run {
    std::unique_ptr<fdtd::Simulation> sim;
    int centre;
};

Run make_run(int cells) {
    fdtd::Config cfg;
    for (int& c : cfg.cells) c = cells;
    cfg.pml_cells = 10;
    Run r{std::make_unique<fdtd::Simulation>(cfg), 0};
    r.centre = r.sim->offset(0) + cells / 2;
    return r;
}

TestResult pml_reflection() {
    Run small = make_run(40), reference = make_run(160);
    const double tau = 20.0 / (2.0 * PI);  // spectrum centred on wavelength 20 cells
    const double t0 = 4.0 * tau;
    const int steps = 300;  // reference walls are 80 cells away: their echo arrives after the window

    // Probe offsets from the dipole; the small box's PML starts 20 cells out.
    const int probes[][3] = {{16, 0, 0}, {16, 16, 0}, {12, 12, 12}, {8, 0, 16}, {0, 16, 8}};
    const int probe_count = int(sizeof probes / sizeof probes[0]);
    std::vector<double> peak(probe_count, 0.0), diff(probe_count, 0.0);

    for (int s = 0; s < steps; ++s) {
        for (Run* r : {&small, &reference}) {
            fdtd::Simulation& sim = *r->sim;
            sim.update_h();
            sim.update_e();
            const double j = gaussian_pulse((s + 0.5) * sim.dt(), tau, t0);
            sim.field(fdtd::Ez)[sim.index(r->centre, r->centre, r->centre)] -= float(sim.dt() * j);
            sim.advance_time();
        }
        for (int p = 0; p < probe_count; ++p) {
            double d2 = 0.0, r2 = 0.0;
            for (int c = 0; c < 3; ++c) {
                const auto comp = fdtd::Component(fdtd::Ex + c);
                const double a = small.sim->field(comp)[small.sim->index(
                    small.centre + probes[p][0], small.centre + probes[p][1], small.centre + probes[p][2])];
                const double b = reference.sim->field(comp)[reference.sim->index(
                    reference.centre + probes[p][0], reference.centre + probes[p][1], reference.centre + probes[p][2])];
                d2 += (a - b) * (a - b);
                r2 += b * b;
            }
            peak[p] = std::max(peak[p], std::sqrt(r2));
            diff[p] = std::max(diff[p], std::sqrt(d2));
        }
    }

    double worst = 0.0;
    std::string detail = "reflected/incident per probe:";
    for (int p = 0; p < probe_count; ++p) {
        const double ratio = diff[p] / peak[p];
        worst = std::max(worst, ratio);
        detail += format(" %.2f%%", 100 * ratio);
    }
    detail += format("; worst %.2f%% (< 1%%)", 100 * worst);
    return {worst < 0.01, detail};
}

REGISTER_TEST(pml_reflection);

}  // namespace
