// Wavefront arrival: on the app's default grid (120^3, dipole at the centre, wavelength 20 cells)
// the wave must reach the wall 60 cells away at t = 60 cells/c, within 2 %. This is the user's
// check "3 m at 10 ns" on the Radio preset (cell 5 cm). Arrival = |E| at the wall node first
// exceeds 1 % of the dipole's far-field amplitude there.

#include "fdtd.h"
#include "test_runner.h"
#include "test_util.h"

namespace {

TestResult wavefront_arrival() {
    fdtd::Config cfg;  // defaults: 120^3 interior, 10-cell PML, Courant 0.5
    fdtd::Simulation sim(cfg);
    const int c0 = sim.offset(0) + 60;
    auto& d = sim.dipole();
    d.enabled = true;
    d.node[0] = d.node[1] = d.node[2] = c0;
    d.omega = 2.0 * PI / 20.0;
    d.ramp_time = 20.0;  // one period, as in the app

    const double distance = 60.0;
    fdtd::ArrivalProbe probe(c0 + 60, c0, c0, 0.01 * fdtd::dipole_far_field(d, distance));
    while (probe.arrival_time() < 0.0 && sim.time() < 2.0 * distance) {
        sim.step();
        probe.update(sim);
    }
    const double t = probe.arrival_time();
    const double err = (t - distance) / distance;
    return {t > 0.0 && std::abs(err) < 0.02,
            format("arrived at t = %.2f cells/c, light needs %.0f (%+.2f%%, limit 2%%) = %.2f ns vs 10 ns on Radio", t,
                   distance, 100 * err, t * 0.05 / 0.299792458)};
}

REGISTER_TEST(wavefront_arrival);

}  // namespace
