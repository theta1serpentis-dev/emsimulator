// Dipole pattern: the app's continuous-wave dipole (wavelength 20 cells) in a 140^3 box.
// In steady state, the amplitude of E_theta (one-frequency DFT over whole periods) must follow
// the far-field law |E_theta| ~ sin(theta) / r:
//   pattern: r |E_theta| / sin(theta) at theta = 30, 45, 60 deg (and 90 deg at phi = 45 deg)
//            within 5 % of its value at theta = 90 deg;
//   fall-off: r |E_theta| at theta = 90 deg, r = 25 and 60 cells, within 5 % of r = 40.
// At r >= 25 cells (kr >= 7.9) near-field terms change |E_theta| by < 1 %.

#include <algorithm>
#include <vector>

#include "fdtd.h"
#include "test_runner.h"
#include "test_util.h"

namespace {

struct Probe {
    int di, dj, dk;  // node offset from the dipole
};

TestResult dipole_pattern() {
    const int cells = 140;
    const double wavelength = 20.0;
    fdtd::Config cfg;
    for (int& c : cfg.cells) c = cells;
    cfg.pml_cells = 10;
    fdtd::Simulation sim(cfg);
    const int c0 = sim.offset(0) + cells / 2;
    auto& d = sim.dipole();
    d.enabled = true;
    d.node[0] = d.node[1] = d.node[2] = c0;
    d.omega = 2.0 * PI / wavelength;
    d.ramp_time = 2.0 * wavelength;

    auto at = [](double r, double theta_deg, double phi_deg) {
        const double th = theta_deg * PI / 180.0, ph = phi_deg * PI / 180.0;
        return Probe{int(std::lround(r * std::sin(th) * std::cos(ph))), int(std::lround(r * std::sin(th) * std::sin(ph))),
                     int(std::lround(r * std::cos(th)))};
    };
    std::vector<Probe> probes = {at(40, 90, 0), at(40, 30, 0), at(40, 45, 0), at(40, 60, 0),
                                 at(40, 90, 45), at(25, 90, 0), at(60, 90, 0)};
    const char* labels[] = {"90", "30", "45", "60", "90/phi45", "r25", "r60"};

    // Steady state everywhere in the box after the wave has crossed it a few times; then 5 periods.
    const int period_steps = int(std::lround(wavelength / sim.dt()));
    const int start = 25 * period_steps, measure = 5 * period_steps;
    std::vector<Phasor> phasors(probes.size(), Phasor{d.omega});
    for (int s = 0; s < start + measure; ++s) {
        sim.step();
        if (s < start) continue;
        for (size_t p = 0; p < probes.size(); ++p) {
            const Probe& pr = probes[p];
            float f[6];
            sim.fields_at_node(c0 + pr.di, c0 + pr.dj, c0 + pr.dk, f);
            // Spherical theta unit vector at the probe's actual (rounded) position.
            const double x = pr.di, y = pr.dj, z = pr.dk, rho = std::sqrt(x * x + y * y), r = std::sqrt(rho * rho + z * z);
            const double e_theta = (f[0] * x * z / rho + f[1] * y * z / rho - f[2] * rho) / r;
            phasors[p].add(e_theta, sim.time());
        }
    }

    // Normalized far-field amplitude r |E_theta| / sin(theta), using the probe's actual position.
    std::vector<double> value(probes.size());
    for (size_t p = 0; p < probes.size(); ++p) {
        const Probe& pr = probes[p];
        const double rho = std::sqrt(double(pr.di) * pr.di + double(pr.dj) * pr.dj);
        const double r = std::sqrt(rho * rho + double(pr.dk) * pr.dk);
        value[p] = phasors[p].amplitude() * r / (rho / r);
    }
    const double ref = value[0];
    double worst_pattern = 0.0, worst_falloff = 0.0;
    std::string detail = "deviation from sin(theta)/r:";
    for (size_t p = 1; p < probes.size(); ++p) {
        const double dev = std::abs(value[p] / ref - 1.0);
        double& worst = p >= 5 ? worst_falloff : worst_pattern;  // probes 5 and 6 are the 1/r checks
        worst = std::max(worst, dev);
        detail += format(" %s %.2f%%", labels[p], 100 * dev);
    }
    detail += format("; worst pattern %.2f%%, 1/r %.2f%% (< 5%%)", 100 * worst_pattern, 100 * worst_falloff);
    return {worst_pattern < 0.05 && worst_falloff < 0.05, detail};
}

REGISTER_TEST(dipole_pattern);

}  // namespace
